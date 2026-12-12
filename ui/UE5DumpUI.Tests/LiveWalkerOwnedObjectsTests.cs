using System;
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
/// [LW-OWNED-OBJECTS] Live Walker's Owned list: the objects whose Outer is the current object. On PUKEY GODDESS SHOT
/// TRICK the GameInstance's fields never list BCS_PlayerProgressSubsystem -- UE keeps it in a C++ map -- yet its
/// Outer is the GameInstance, so this list is the way from one to the other.
/// </summary>
public class LiveWalkerOwnedObjectsTests
{
    private const string GiAddr = "0x7FEDFBFB6C00";
    private const string GiName = "GameInstance_2147482542";
    private const string SubAddr = "0x7FEFBBFBB000";
    private const string SubName = "BCS_PlayerProgressSubsystem_2147482475";

    private sealed class OwnedStub : StubDumpService
    {
        public OwnedObjectsResult Result { get; set; } = new();
        public TaskCompletionSource<OwnedObjectsResult>? Gate { get; set; }
        public List<string> Asked { get; } = new();

        public override Task<OwnedObjectsResult> FindObjectsWithOuterAsync(string addr, int limit = 1000,
                                                                            CancellationToken ct = default)
        {
            Asked.Add(addr);
            return Gate?.Task ?? Task.FromResult(Result);
        }

        public override Task<GameEngineResult> ResolveGameEngineAsync(CancellationToken ct = default)
            => Task.FromResult(new GameEngineResult { Found = true, Address = EngineAddr, ClassName = "GameEngine" });

        // GWorld -> its one subsystem, for a Locate.
        public override Task<GWorldPathResult> FindPathFromGWorldAsync(
            string target, string? objectAddr = null, int maxDepth = 5, CancellationToken ct = default,
            string rootKind = "gworld", bool deep = false, int containerDepth = 1)
            => Task.FromResult(new GWorldPathResult
            {
                Found = true, Status = "ok", RootAddr = WorldAddr, RootName = "LV_Bar",
                TargetObj = SubAddr, TargetName = SubName, TargetClass = "BCS_PlayerProgressSubsystem", Depth = 1,
                Steps = new List<GWorldPathStep>
                {
                    new() { From = WorldAddr, To = SubAddr, FieldOffset = 0x1B0, FieldName = "Progress",
                            FieldType = "ObjectProperty", ToName = SubName, ToClass = "BCS_PlayerProgressSubsystem" },
                },
            });
    }

    private const string EngineAddr = "0x7FED00001000";
    private const string WorldAddr = "0x7FED00002000";

    private static InstanceResult Row(string addr, string name, string cls, int index)
        => new() { Address = addr, Name = name, ClassName = cls, Index = index, OuterAddr = GiAddr };

    private static OwnedObjectsResult TwoSubsystems(bool truncated = false, bool aborted = false) => new()
    {
        Objects = new List<InstanceResult>
        {
            Row(SubAddr, SubName, "BCS_PlayerProgressSubsystem", 33672),
            Row("0x7FEFBBFC1000", "BCS_SaveSubsystem_2147482476", "BCS_SaveSubsystem", 33680),
        },
        Scanned = 46289, Truncated = truncated, Aborted = aborted,
    };

    private static async Task<(LiveWalkerViewModel Vm, OwnedStub Dump)> OnGameInstance(OwnedObjectsResult result)
    {
        var dump = new OwnedStub { Result = result };
        dump.RegisterStruct(GiAddr, new InstanceWalkResult
        {
            Address = GiAddr, Name = GiName, ClassName = "GameInstance", Fields = new List<LiveFieldValue>(),
        });
        dump.RegisterStruct(SubAddr, new InstanceWalkResult
        {
            Address = SubAddr, Name = SubName, ClassName = "BCS_PlayerProgressSubsystem", OuterAddr = GiAddr,
            Fields = new List<LiveFieldValue>(),
        });
        dump.RegisterStruct(EngineAddr, new InstanceWalkResult
        {
            Address = EngineAddr, Name = "GameEngine_2147482647", ClassName = "GameEngine",
            Fields = new List<LiveFieldValue>(),
        });
        dump.RegisterStruct(WorldAddr, new InstanceWalkResult
        {
            Address = WorldAddr, Name = "LV_Bar", ClassName = "World", Fields = new List<LiveFieldValue>(),
        });
        var vm = new LiveWalkerViewModel(dump, new MockLoggingService(), new MockPlatformService(Path.GetTempPath()))
        {
            GWorldLocateDepth = 7,
        };
        await vm.NavigateToAddressCommand.ExecuteAsync(GiAddr);
        return (vm, dump);
    }

    [Fact]
    public async Task Owned_ListsWhatTheObjectOwns_AndNamesIt()
    {
        var (vm, dump) = await OnGameInstance(TwoSubsystems());

        await vm.FindOwnedObjectsCommand.ExecuteAsync(null);

        Assert.Equal(new[] { GiAddr }, dump.Asked);
        Assert.True(vm.HasOwnedObjects);
        Assert.Equal(new[] { SubName, "BCS_SaveSubsystem_2147482476" }, vm.OwnedObjects.Select(o => o.Name));
        Assert.Contains(GiName, vm.OwnedObjectsHeader);
        Assert.Contains("(2)", vm.OwnedObjectsHeader);
        Assert.Contains("Found 2 ", vm.StatusText);
    }

    [Fact]
    public async Task Owned_None_StillShowsThePanel_AndSaysNothingHasThisOuter()
    {
        var (vm, _) = await OnGameInstance(new OwnedObjectsResult { Scanned = 46289 });

        await vm.FindOwnedObjectsCommand.ExecuteAsync(null);

        Assert.True(vm.HasOwnedObjects);
        Assert.Empty(vm.OwnedObjects);
        Assert.Contains("none", vm.OwnedObjectsHeader);
        Assert.Contains(GiName, vm.StatusText);
    }

    [Theory]
    [InlineData(true, false, "more exist")]
    [InlineData(false, true, "incomplete")]
    public async Task Owned_ACappedOrCutShortList_SaysSo(bool truncated, bool aborted, string said)
    {
        var (vm, _) = await OnGameInstance(TwoSubsystems(truncated, aborted));

        await vm.FindOwnedObjectsCommand.ExecuteAsync(null);

        Assert.Contains(said, vm.OwnedObjectsHeader);
        Assert.Contains(said, vm.StatusText);
    }

    [Fact]
    public async Task Owned_AControlList_NeitherCappedNorCut_SaysNeither()
    {
        var (vm, _) = await OnGameInstance(TwoSubsystems());

        await vm.FindOwnedObjectsCommand.ExecuteAsync(null);

        Assert.DoesNotContain("more exist", vm.OwnedObjectsHeader);
        Assert.DoesNotContain("incomplete", vm.OwnedObjectsHeader);
    }

    [Fact]
    public async Task Owned_AnswerAfterTheWalkerMoved_IsDiscarded()
    {
        var (vm, dump) = await OnGameInstance(TwoSubsystems());
        dump.Gate = new TaskCompletionSource<OwnedObjectsResult>();

        var scan = vm.FindOwnedObjectsCommand.ExecuteAsync(null);
        await vm.NavigateToAddressCommand.ExecuteAsync(SubAddr);
        dump.Gate.SetResult(TwoSubsystems());
        await scan;

        Assert.Empty(vm.OwnedObjects);
        Assert.False(vm.HasOwnedObjects);
        Assert.Contains("discarded", vm.StatusText);
    }

    /// <summary>Re-walking the SAME address mid-scan is a new crumb: the late list belongs to the old one.</summary>
    [Fact]
    public async Task Owned_AnswerAfterTheSameObjectWasReopened_IsDiscarded()
    {
        var (vm, dump) = await OnGameInstance(TwoSubsystems());
        dump.Gate = new TaskCompletionSource<OwnedObjectsResult>();

        var scan = vm.FindOwnedObjectsCommand.ExecuteAsync(null);
        await vm.NavigateToAddressCommand.ExecuteAsync(GiAddr);
        dump.Gate.SetResult(TwoSubsystems());
        await scan;

        Assert.Equal(GiAddr, vm.CurrentAddress);
        Assert.False(vm.HasOwnedObjects);
        Assert.Contains("discarded", vm.StatusText);
    }

    [Fact]
    public async Task Disconnect_PutsTheListAway()
    {
        var (vm, _) = await OnGameInstance(TwoSubsystems());
        await vm.FindOwnedObjectsCommand.ExecuteAsync(null);
        Assert.True(vm.HasOwnedObjects);

        vm.ClearOnDisconnect();

        Assert.False(vm.HasOwnedObjects);
        Assert.Empty(vm.OwnedObjects);
        Assert.Equal("", vm.OwnedObjectsHeader);
    }

    [Fact]
    public async Task StartFromGameEngine_PutsTheListAway()
    {
        var (vm, _) = await OnGameInstance(TwoSubsystems());
        await vm.FindOwnedObjectsCommand.ExecuteAsync(null);
        Assert.True(vm.HasOwnedObjects);

        await vm.StartFromGameEngineCommand.ExecuteAsync(null);

        Assert.Equal(EngineAddr, vm.CurrentAddress);
        Assert.False(vm.HasOwnedObjects);
        Assert.Empty(vm.OwnedObjects);
    }

    [Fact]
    public async Task LocateInGWorld_PutsTheListAway()
    {
        var (vm, _) = await OnGameInstance(TwoSubsystems());
        await vm.FindOwnedObjectsCommand.ExecuteAsync(null);
        Assert.True(vm.HasOwnedObjects);

        await vm.LocateInGWorldAsync(SubAddr, 0, null, stopAtParent: false, ct: TestContext.Current.CancellationToken);

        Assert.Equal(SubAddr, vm.CurrentAddress);
        Assert.False(vm.HasOwnedObjects);
        Assert.Empty(vm.OwnedObjects);
    }

    [Fact]
    public async Task Open_ReRootsAtTheOwnedObject_AndSaysWhoOwnsIt()
    {
        var (vm, _) = await OnGameInstance(TwoSubsystems());
        await vm.FindOwnedObjectsCommand.ExecuteAsync(null);

        await vm.OpenOwnedObjectCommand.ExecuteAsync(vm.OwnedObjects[0]);

        Assert.Equal(SubAddr, vm.CurrentAddress);
        Assert.Single(vm.Breadcrumbs);
        Assert.Contains(SubName, vm.StatusText);
        Assert.Contains(GiName, vm.StatusText);
        // A re-root is about another object: the list it came from is put away, as Find Refs' is.
        Assert.False(vm.HasOwnedObjects);
        Assert.Empty(vm.OwnedObjects);
    }

    [Fact]
    public async Task Clear_HidesTheList()
    {
        var (vm, _) = await OnGameInstance(TwoSubsystems());
        await vm.FindOwnedObjectsCommand.ExecuteAsync(null);
        Assert.True(vm.HasOwnedObjects);

        vm.ClearOwnedObjectsCommand.Execute(null);

        Assert.False(vm.HasOwnedObjects);
        Assert.Empty(vm.OwnedObjects);
    }
}
