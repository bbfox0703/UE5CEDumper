using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using UE5DumpUI.Models;
using UE5DumpUI.ViewModels;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// [BOOKMARK-RERESOLVE-HANDLE-ELEMENT] Locate puts a hop through one element of a weak array, a delegate's invocation
/// list or a struct element's weak member in ONE crumb named after the container field, with the element's index in
/// its label. After a game restart the re-walk finds that field by name and offset, but the field itself holds no
/// pointer: the element's target is in the walk's element list. These tests check the re-walk takes it from there,
/// by the label's index, and checks the class the crumb reached when it was saved.
/// </summary>
public class BookmarkReresolveHandleTests
{
    private static LiveFieldValue Multicast(params (string Addr, string Name, string Cls)[] bindings) => new()
    {
        Name = "OnUpdatedAlcohol", Offset = 0xD0, TypeName = "MulticastInlineDelegateProperty",
        ArrayCount = bindings.Length, ArrayInnerType = "DelegateProperty",
        ArrayElements = bindings.Select((b, i) => new ArrayElementValue
        {
            Index = i, PtrAddress = b.Addr, PtrName = b.Name, PtrClassName = b.Cls,
        }).ToList(),
    };

    private static BreadcrumbItem HandleCrumb(string label, string cls, string field = "OnUpdatedAlcohol",
                                              int offset = 0xD0) => new()
    {
        Address = "0xDEAD", Label = label, FieldName = field, FieldOffset = offset,
        TargetClassName = cls, IsPointerDeref = true, IsHandleHop = true,
    };

    [Fact]
    public void Multicast_TakesTheBindingAtTheLabelsIndex()
    {
        var hop = LiveWalkerViewModel.ResolveHandleCrumbTarget(
            Multicast(("0xA", "Gauge_0", "Gauge_C"), ("0xB", "BP_Bartender_C_0", "BP_Bartender_C")),
            HandleCrumb("BP_Bartender_C_0[1]", "BP_Bartender_C"));
        Assert.Equal(("0xB", 1), hop);
    }

    [Fact]
    public void Multicast_BindingMoved_TakesTheOneOfTheSavedClass()
    {
        var hop = LiveWalkerViewModel.ResolveHandleCrumbTarget(
            Multicast(("0xB", "BP_Bartender_C_0", "BP_Bartender_C"), ("0xA", "Gauge_0", "Gauge_C")),
            HandleCrumb("BP_Bartender_C_0[1]", "BP_Bartender_C"));
        Assert.Equal(("0xB", 0), hop);
    }

    [Fact]
    public void Multicast_SavedSlotHoldsAnotherClassAndTwoHoldTheSavedOne_Refuses()
    {
        Assert.Null(LiveWalkerViewModel.ResolveHandleCrumbTarget(
            Multicast(("0xB", "BP_Bartender_C_0", "BP_Bartender_C"), ("0xA", "Gauge_0", "Gauge_C"),
                      ("0xC", "BP_Bartender_C_1", "BP_Bartender_C")),
            HandleCrumb("BP_Bartender_C_0[1]", "BP_Bartender_C")));
    }

    [Fact]
    public void Multicast_NoBindingOfTheSavedClass_Refuses()
    {
        Assert.Null(LiveWalkerViewModel.ResolveHandleCrumbTarget(
            Multicast(("0xA", "Gauge_0", "Gauge_C")), HandleCrumb("BP_Bartender_C_0[0]", "BP_Bartender_C")));
    }

    [Fact]
    public void Multicast_ListedInPart_SavedSlotHoldsAnotherClass_Refuses()
    {
        // The unlisted bindings may hold the saved class, so one listed match is not unique.
        var field = Multicast(("0xA", "Gauge_0", "Gauge_C"), ("0xB", "BP_Bartender_C_0", "BP_Bartender_C"));
        field.ArrayCount = 5;
        Assert.Null(LiveWalkerViewModel.ResolveHandleCrumbTarget(field, HandleCrumb("X[0]", "BP_Bartender_C")));
    }

    [Fact]
    public void Multicast_NoSavedClass_KeepsTheIndex()
    {
        var hop = LiveWalkerViewModel.ResolveHandleCrumbTarget(
            Multicast(("0xA", "Gauge_0", "Gauge_C"), ("0xB", "BP_Bartender_C_0", "BP_Bartender_C")),
            HandleCrumb("Gauge_0[0]", ""));
        Assert.Equal(("0xA", 0), hop);
    }

    [Fact]
    public void WeakArray_TakesTheElementAtTheLabelsIndex()
    {
        var field = new LiveFieldValue
        {
            Name = "Watchers", Offset = 0x40, TypeName = "ArrayProperty",
            ArrayCount = 2, ArrayInnerType = "WeakObjectProperty",
            ArrayElements = new()
            {
                new() { Index = 0, PtrAddress = "0x0" },
                new() { Index = 1, PtrAddress = "0xW", PtrName = "Watcher_1", PtrClassName = "Watcher" },
            },
        };
        Assert.Equal(("0xW", 1),
            LiveWalkerViewModel.ResolveHandleCrumbTarget(field, HandleCrumb("Watcher_1[1]", "Watcher", "Watchers", 0x40)));
    }

    [Fact]
    public void StructArray_TakesTheElementsWeakMemberOfTheSavedClass()
    {
        var field = new LiveFieldValue
        {
            Name = "Entries", Offset = 0x60, TypeName = "ArrayProperty",
            ArrayCount = 2, ArrayInnerType = "StructProperty", ArrayStructType = "FEntry",
            ArrayElements = new()
            {
                new() { Index = 0, StructFields = new()
                {
                    new() { Name = "Owner", TypeName = "WeakObjectProperty", Offset = 0, PtrAddress = "0xO0",
                            PtrClassName = "Ledger" },
                } },
                new() { Index = 1, StructFields = new()
                {
                    new() { Name = "Count", TypeName = "IntProperty", Offset = 8, Value = "3" },
                    new() { Name = "Owner", TypeName = "WeakObjectProperty", Offset = 0, PtrAddress = "0xO1",
                            PtrName = "Ledger_1", PtrClassName = "Ledger" },
                } },
            },
        };
        Assert.Equal(("0xO1", 1),
            LiveWalkerViewModel.ResolveHandleCrumbTarget(field, HandleCrumb("Ledger_1[1]", "Ledger", "Entries", 0x60)));
    }

    /// <summary>Locate follows a struct element's delegate, soft, lazy, optional and nested-struct members too, and its
    /// crumb does not say which member it took; the walk shows a pointer for a top-level weak member only. With such a
    /// member in the element, the one visible weak member of the saved class may not be the one the hop went through,
    /// so the element is refused rather than answered.</summary>
    [Theory]
    [InlineData("DelegateProperty")]
    [InlineData("SoftObjectProperty")]
    [InlineData("LazyObjectProperty")]
    [InlineData("MulticastInlineDelegateProperty")]
    [InlineData("OptionalProperty")]
    [InlineData("StructProperty")]
    public void StructArray_WithAMemberTheWalkCannotResolve_Refuses(string hiddenType)
    {
        var field = new LiveFieldValue
        {
            Name = "Entries", Offset = 0x60, TypeName = "ArrayProperty",
            ArrayCount = 1, ArrayInnerType = "StructProperty", ArrayStructType = "FEntry",
            ArrayElements = new()
            {
                new() { Index = 0, StructFields = new()
                {
                    new() { Name = "OnDone", TypeName = hiddenType, Offset = 0, Value = "BP_Npc_C_3::Done" },
                    new() { Name = "Source", TypeName = "WeakObjectProperty", Offset = 0x18, PtrAddress = "0xB",
                            PtrName = "BP_Npc_C_7", PtrClassName = "BP_Npc_C" },
                } },
            },
        };
        Assert.Null(LiveWalkerViewModel.ResolveHandleCrumbTarget(field, HandleCrumb("BP_Npc_C_3[0]", "BP_Npc_C", "Entries", 0x60)));
    }

    [Fact]
    public void SingleWeakField_TakesItsPointerAndHasNoIndex()
    {
        var field = new LiveFieldValue
        {
            Name = "Target", Offset = 0x28, TypeName = "WeakObjectProperty", PtrAddress = "0xT", PtrViaHandle = true,
        };
        Assert.Equal(("0xT", -1),
            LiveWalkerViewModel.ResolveHandleCrumbTarget(field, HandleCrumb("Enemy_0", "Enemy", "Target", 0x28)));
    }

    [Fact]
    public void AMapField_Refuses()
    {
        // A map's elements carry no struct members, so a handle inside a map value cannot be found again.
        var field = new LiveFieldValue
        {
            Name = "ByKey", Offset = 0x70, TypeName = "MapProperty", MapCount = 1, MapKeyType = "NameProperty",
            MapValueType = "StructProperty",
        };
        Assert.Null(LiveWalkerViewModel.ResolveHandleCrumbTarget(field, HandleCrumb("Ledger_1[0]", "Ledger", "ByKey", 0x70)));
    }

    /// <summary>The restart itself: every saved address is dead, and the handle crumb's binding moved to another
    /// slot. The spine is re-walked from the live GWorld through the binding to the live object.</summary>
    [Fact]
    public async Task LoadBookmark_ThroughAMulticastBinding_ReresolvesAfterGameRestart()
    {
        var dump = new StubDumpService();   // WalkWorldAsync default -> WorldAddr "0xA8B0"
        dump.RegisterStruct("0xA8B0", new InstanceWalkResult
        {
            Name = "World", ClassName = "World", Address = "0xA8B0",
            Fields = new() { new() { Name = "GameState", Offset = 432, TypeName = "ObjectProperty", PtrAddress = "0xGS_LIVE" } },
        });
        dump.RegisterStruct("0xGS_LIVE", new InstanceWalkResult
        {
            Name = "GameState", ClassName = "GameState", Address = "0xGS_LIVE",
            Fields = new() { Multicast(("0xBART_LIVE", "BP_Bartender_C_0", "BP_Bartender_C"), ("0xG", "Gauge_0", "Gauge_C")) },
        });
        dump.RegisterStruct("0xBART_LIVE", new InstanceWalkResult
        {
            Name = "BP_Bartender_C_0", ClassName = "BP_Bartender_C", Address = "0xBART_LIVE",
            Fields = new() { new() { Name = "Drunk", Offset = 0x300, TypeName = "FloatProperty", TypedValue = "0.5" } },
        });

        var vm = new LiveWalkerViewModel(dump, new MockLoggingService(), new MockPlatformService(Path.GetTempPath()));
        var slot = vm.BookmarkSlots[0];
        slot.SavedClassName = "BP_Bartender_C";
        slot.SavedObjectName = "BP_Bartender_C_0";
        slot.SavedAddress = "0xDEADBART";
        slot.SavedBreadcrumbs = new List<BreadcrumbItem>
        {
            new() { Address = "0xDEADWORLD", Label = "GWorld", FieldName = "GWorld", IsPointerDeref = true },
            new() { Address = "0xDEADGS", Label = "GameState", FieldName = "GameState", FieldOffset = 432,
                    IsPointerDeref = true, TargetClassName = "GameState" },
            HandleCrumb("BP_Bartender_C_0[1]", "BP_Bartender_C"),
        };
        slot.SavedSelectedFields = new() { new BookmarkFieldRef("Drunk", 0x300) };
        slot.IsOccupied = true;

        await vm.LoadBookmarkCommand.ExecuteAsync(slot);

        Assert.Equal("0xBART_LIVE", vm.Breadcrumbs[^1].Address);
        Assert.True(vm.Breadcrumbs[^1].IsHandleHop);              // the export still re-roots here
        Assert.Equal("BP_Bartender_C_0[0]", vm.Breadcrumbs[^1].Label);   // the slot it is in now
        Assert.Equal("0xGS_LIVE", vm.Breadcrumbs[1].Address);
        Assert.Equal("BP_Bartender_C", vm.CurrentClassName);
    }
}
