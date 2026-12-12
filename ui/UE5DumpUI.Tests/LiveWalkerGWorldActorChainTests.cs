using UE5DumpUI.Models;
using UE5DumpUI.Services;
using UE5DumpUI.ViewModels;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// The GWorld actor list is NOT a list of fields, and a CE pointer chain must not pretend
/// it is.
///
/// <para>The hazard: "Start from GWorld" lists actors such as KernelActor / TaskActor /
/// RecastNavMesh-Enemy. Drill one and Copy CE XML, and an actor row exported with
/// <c>Offset = 0</c> as if that were a real field offset makes CE resolve
/// <c>base P-&gt;603BB0A0</c> then <c>KernelActor (0) P-&gt;144AF6408</c> — an address inside
/// the executable image. <c>144AF6408</c> is the value at <c>UWorld + 0</c>, i.e. the world's
/// VTABLE POINTER.</para>
///
/// <para>The rows come from <c>Aura::FindActorsInLevel</c>, which reconstructs the list from
/// each actor's <c>Outer</c> — <c>ULevel::Actors</c> carries no UPROPERTY, so
/// there is no offset AND no element index from the world to an actor. The Locate-in-GWorld
/// path marks the same thing (<c>PathStepToBreadcrumbs</c> stamps <c>FieldOffset = -1</c> for a
/// "LevelActor" step), and the actor list must carry the same marker.</para>
/// </summary>
public class LiveWalkerGWorldActorChainTests
{
    private const string WorldAddr = "0x603BB0A0";
    private const string ActorAddr = "0x64AF68C0";

    private sealed class WorldStub : StubDumpService
    {
        public override Task<WorldWalkResult> WalkWorldAsync(int actorLimit = 200, int arrayLimit = 64,
            CancellationToken ct = default)
            => Task.FromResult(new WorldWalkResult
            {
                WorldAddr = WorldAddr, WorldName = "LV_Xrd777_P",
                LevelAddr = "0x4DCEFA80", LevelName = "PersistentLevel", LevelOffset = 0x30,
                ActorCount = 1, ActorTotal = 1,
                Actors = new List<ActorInfo>
                {
                    new()
                    {
                        Address = ActorAddr, Name = "KernelActor", ClassName = "KernelActor", Index = 1,
                        Components = new List<ComponentInfo>
                        {
                            new() { Address = "0x64AF7000", Name = "SceneComp", ClassName = "SceneComponent" },
                        },
                    },
                },
            });
    }

    private static (LiveWalkerViewModel vm, MockPlatformService platform, MockLoggingService log) MakeVmL()
    {
        var dump = new WorldStub();
        // The object the user drills into: one plain scalar field at a real offset, so the
        // export has a leaf to emit under whatever root it ends up choosing.
        dump.RegisterStruct(ActorAddr, new InstanceWalkResult
        {
            Address = ActorAddr,
            Name = "KernelActor_2147481774",
            ClassName = "KernelActor",
            Fields = new List<LiveFieldValue>
            {
                new() { Name = "TickInterval", TypeName = "FloatProperty", Offset = 0x28, Size = 4 },
            },
        });
        var platform = new MockPlatformService(Path.GetTempPath());
        var log = new MockLoggingService();
        var vm = new LiveWalkerViewModel(dump, log, platform);
        return (vm, platform, log);
    }

    private static (LiveWalkerViewModel vm, MockPlatformService platform) MakeVm()
    {
        var (vm, platform, _) = MakeVmL();
        return (vm, platform);
    }

    /// <summary>
    /// An actor row published by walk_world must declare that it has no parent offset.
    /// Offset itself stays 0 (bookmarks and same-layout row reuse key on it); the flag is
    /// what stops every downstream consumer from reading that 0 as "+0".
    /// </summary>
    [Fact]
    public async Task WorldActorRows_DeclareNoParentOffset()
    {
        var (vm, _) = MakeVm();
        await vm.StartFromWorldCommand.ExecuteAsync(null);

        var pLevel = Assert.Single(vm.Fields, f => f.Name == "PersistentLevel");
        var actor = Assert.Single(vm.Fields, f => f.Name == "KernelActor");
        var comp = Assert.Single(vm.Fields, f => f.Name.Trim() == "KernelActor.SceneComp");

        // PersistentLevel IS a real reflected field of UWorld and must stay chainable — if
        // this ever flips, the marker has over-reached and killed the one honest hop here.
        Assert.False(pLevel.HasNoParentOffset);
        Assert.Equal(0x30, pLevel.Offset);
        Assert.Equal("0x30", pLevel.OffsetDisplay);

        Assert.True(actor.HasNoParentOffset);
        Assert.True(comp.HasNoParentOffset);
        // Displayed as an em dash, not "0x0" — "0x0" is what made it look like a field.
        Assert.Equal("—", actor.OffsetDisplay);
        Assert.Equal("—", comp.OffsetDisplay);
    }

    /// <summary>
    /// Navigating into an actor row stamps the -1 sentinel already used by
    /// <c>PathStepToBreadcrumbs</c> for the same hop, so every consumer that tests
    /// <c>FieldOffset &gt;= 0</c> (the AA-script gate) sees it.
    /// </summary>
    [Fact]
    public async Task NavigatingIntoAWorldActor_StampsTheNoOffsetSentinel()
    {
        var (vm, _) = MakeVm();
        await vm.StartFromWorldCommand.ExecuteAsync(null);
        var actor = Assert.Single(vm.Fields, f => f.Name == "KernelActor");

        await vm.NavigateToFieldCommand.ExecuteAsync(actor);

        Assert.Equal(2, vm.Breadcrumbs.Count);
        Assert.Equal(0, vm.Breadcrumbs[0].FieldOffset);       // the GWorld anchor itself
        Assert.True(vm.Breadcrumbs[1].FieldOffset < 0);
    }

    /// <summary>
    /// The end-to-end claim: the copied XML must not contain a <c>[GWorld] + 0</c> hop, and
    /// must be rooted on the actor's own address.
    /// </summary>
    [Fact]
    public async Task CopyCeXml_FromAWorldActor_RootsOnTheActorNotOnGWorldPlusZero()
    {
        var (vm, platform) = MakeVm();
        await vm.StartFromWorldCommand.ExecuteAsync(null);
        await vm.NavigateToFieldCommand.ExecuteAsync(
            Assert.Single(vm.Fields, f => f.Name == "KernelActor"));

        await vm.ExportCeXmlCommand.ExecuteAsync(null);

        var xml = platform.LastClipboard;
        // Name the holder rather than asserting a bare non-null: an export that bailed and
        // an export that threw look identical through Assert.NotNull.
        Assert.True(xml != null,
            $"export copied nothing - status='{vm.StatusText}' error='{vm.ErrorMessage}'");

        // Rooted on the actor. The world address must not appear at all — if it does, the
        // chain still starts at GWorld and still has to invent a hop to reach the actor.
        Assert.Contains("64AF68C0", xml, StringComparison.OrdinalIgnoreCase);
        Assert.DoesNotContain("603BB0A0", xml, StringComparison.OrdinalIgnoreCase);

        // The leaf offset survives the re-anchor: it is relative to the actor, which is now
        // the root, so it is unchanged.
        Assert.Contains("+28", xml);

        // And the user is told the chain is session-only rather than silently handed one.
        Assert.Contains("re-rooted", vm.StatusText, StringComparison.OrdinalIgnoreCase);
    }

    /// <summary>
    /// The same hazard in a second export. "Copy CE AA Script" emits a RESTART-STABLE
    /// script that walks GWorld -> ... -> the object at enable time, gated on every hop
    /// below the root having a real offset (<c>FieldOffset &gt;= 0</c>). The gate is only as
    /// good as the crumb: an actor crumb that says 0 sends the script walking
    /// <c>[GWorld] + 0</c> into the world's vtable to register a symbol there.
    /// </summary>
    [Fact]
    public async Task CeAaScript_FromAWorldActor_RefusesTheGWorldWalk()
    {
        var (vm, platform) = MakeVm();
        // A resolvable GWorld base, so the "walk from GWorld" branch is genuinely available
        // — without it the fallback would be taken for an unrelated reason and the test
        // would pass even with an actor crumb that says 0.
        vm.SetEngineState(new EngineState { GWorldAddr = "0x4C8003" });

        await vm.StartFromWorldCommand.ExecuteAsync(null);
        await vm.NavigateToFieldCommand.ExecuteAsync(
            Assert.Single(vm.Fields, f => f.Name == "KernelActor"));

        await vm.GenerateCeAAScriptCommand.ExecuteAsync(null);

        Assert.Contains("not forward-walkable", vm.StatusText);
        var xml = platform.LastClipboard;
        Assert.True(xml != null, $"no script produced - status='{vm.StatusText}' error='{vm.ErrorMessage}'");
        Assert.DoesNotContain("4C8003", xml, StringComparison.OrdinalIgnoreCase);
        Assert.Contains("64AF68C0", xml, StringComparison.OrdinalIgnoreCase);
    }

    /// <summary>
    /// The re-anchor must be stated in the LOG, not only in StatusText.
    ///
    /// <para>Without its own line, the only trace the re-anchor leaves in the logs is a
    /// <c>bcCount</c> smaller than the crumb count in the same line's <c>BC=</c> trace.
    /// That is a real witness, but it reads as a contradiction, and it is
    /// indistinguishable from an export legitimately rooted on a one-crumb spine — a walk
    /// rooted on GameEngine produces the identical <c>bcCount=1 / AOB=False</c> pair.
    /// StatusText reaches no log and is overwritten by the next status.</para>
    /// </summary>
    [Fact]
    public async Task CopyCeXml_FromAWorldActor_SaysInTheLogThatItReanchored()
    {
        var (vm, _, log) = MakeVmL();
        await vm.StartFromWorldCommand.ExecuteAsync(null);
        await vm.NavigateToFieldCommand.ExecuteAsync(
            Assert.Single(vm.Fields, f => f.Name == "KernelActor"));

        await vm.ExportCeXmlCommand.ExecuteAsync(null);

        var line = Assert.Single(log.Messages, m => m.Contains("re-anchored", StringComparison.Ordinal));
        Assert.Contains("dropped 1 offset-less hop", line, StringComparison.Ordinal);
        Assert.Contains(ActorAddr, line, StringComparison.OrdinalIgnoreCase);
    }

    /// <summary>
    /// ...and must say nothing when it did not fire, or the line becomes noise that a
    /// reader learns to skip.
    /// </summary>
    [Fact]
    public async Task OrdinaryExport_LogsNoReanchor()
    {
        var (vm, _, log) = MakeVmL();
        await vm.StartFromWorldCommand.ExecuteAsync(null);
        await vm.NavigateToFieldCommand.ExecuteAsync(
            Assert.Single(vm.Fields, f => f.Name == "PersistentLevel"));

        await vm.ExportCeXmlCommand.ExecuteAsync(null);

        Assert.DoesNotContain(log.Messages, m => m.Contains("re-anchored", StringComparison.Ordinal));
    }

    /// <summary>
    /// A spine with no offset-less hop is untouched, and the note stays empty — the
    /// re-anchor must not fire on ordinary navigation.
    /// </summary>
    [Fact]
    public void OrdinarySpine_IsNotReanchoredAndSaysNothing()
    {
        var spine = new List<BreadcrumbItem>
        {
            new() { Address = "0x1000", Label = "GWorld", FieldName = "GWorld", FieldOffset = 0 },
            new() { Address = "0x2000", Label = "GameState", FieldName = "GameState", FieldOffset = 0x120,
                    IsPointerDeref = true },
            new() { Address = "0x3000", Label = "Pawn", FieldName = "Pawn", FieldOffset = 0x40,
                    IsPointerDeref = true },
        };

        var after = CeXmlExportService.AnchorAtLastUnchainableHop(spine);

        Assert.Same(spine, after);
        Assert.Equal("", LiveWalkerViewModel.ReanchorNote(spine, after));
    }

    /// <summary>
    /// Re-anchoring keeps the DEEPEST offset-less hop, not the first: a spine that leaves the
    /// actor list and re-enters it (GWorld → actor → its world → another actor) must root on
    /// the second actor, or the chain re-acquires an unwalkable hop below its own root.
    /// </summary>
    [Fact]
    public void Reanchor_KeepsTheDeepestOffsetLessHop()
    {
        var spine = new List<BreadcrumbItem>
        {
            new() { Address = "0x1000", Label = "GWorld", FieldName = "GWorld",      FieldOffset = 0 },
            new() { Address = "0x2000", Label = "ActorA", FieldName = "ActorA",      FieldOffset = -1 },
            new() { Address = "0x1000", Label = "World",  FieldName = "OwningWorld", FieldOffset = 0x18,
                    IsPointerDeref = true },
            new() { Address = "0x4000", Label = "ActorB", FieldName = "ActorB",      FieldOffset = -1 },
            new() { Address = "0x5000", Label = "Mesh",   FieldName = "Mesh",        FieldOffset = 0x88,
                    IsPointerDeref = true },
        };

        var after = CeXmlExportService.AnchorAtLastUnchainableHop(spine);

        Assert.Equal(2, after.Count);
        Assert.Equal("ActorB", after[0].Label);
        Assert.Equal("Mesh", after[1].Label);
        Assert.True(after[1].FieldOffset >= 0);

        // Idempotent: the surviving root's own -1 is never re-examined.
        Assert.Same(after, CeXmlExportService.AnchorAtLastUnchainableHop(after));
    }

    /// <summary>[LOCATE-PREFER-RAW-PATH] The status says a raw path replaced a handle path, and that a kept handle path
    /// may hide a raw one when the raw search was cut short; a raw pass that found nothing, or none at all, adds
    /// nothing.</summary>
    [Fact]
    public void RawPassNote_SaysWhatLocateChose()
    {
        var replaced = LiveWalkerViewModel.RawPassNote(new GWorldPathResult { RawPass = "replaced", SkippedHandleHops = 2 });
        Assert.Contains("2-hop", replaced);
        Assert.Contains("skipped", replaced);
        Assert.Contains("ran out", LiveWalkerViewModel.RawPassNote(new GWorldPathResult { RawPass = "aborted" }));
        Assert.Contains("ran out", LiveWalkerViewModel.RawPassNote(new GWorldPathResult { RawPass = "visited_cap" }));
        Assert.Equal("", LiveWalkerViewModel.RawPassNote(new GWorldPathResult { RawPass = "not_reachable" }));
        Assert.Equal("", LiveWalkerViewModel.RawPassNote(new GWorldPathResult()));
    }

    /// <summary>
    /// The log must not print the sentinel as <c>0xFFFFFFFF</c>. Logs are this project's
    /// primary evidence channel (docs/log-verification-checklist.md), and that spelling is
    /// confusable with the defect the sentinel exists to prevent — a reader grepping for
    /// <c>FFFFFFFF</c> would hit a CORRECTLY-marked hop and read it as the bug.
    /// </summary>
    [Fact]
    public void CrumbOffset_IsLoggedByMeaning_NotAsFFFFFFFF()
    {
        Assert.Equal("none", LiveWalkerViewModel.FormatCrumbOffset(-1));
        Assert.Equal("0x0",  LiveWalkerViewModel.FormatCrumbOffset(0));
        Assert.Equal("0x28", LiveWalkerViewModel.FormatCrumbOffset(0x28));
    }

    /// <summary>
    /// The generator refuses an un-anchored spine instead of formatting -1 as "+FFFFFFFF".
    /// This is the invariant behind the re-anchor: a future export path that forgets to call
    /// it fails loudly rather than handing the user a table that walks into the image.
    /// </summary>
    [Fact]
    public void Generator_RefusesAnUnanchoredSpine()
    {
        var spine = new List<BreadcrumbItem>
        {
            new() { Address = "0x1000", Label = "GWorld", FieldName = "GWorld", FieldOffset = 0 },
            new() { Address = "0x2000", Label = "KernelActor", FieldName = "KernelActor", FieldOffset = -1 },
        };

        var ex = Assert.Throws<InvalidOperationException>(() =>
            CeXmlExportService.GenerateHierarchicalXml(
                "0x1000", "GWorld", spine,
                new List<LiveFieldValue> { new() { Name = "X", TypeName = "IntProperty", Offset = 4, Size = 4 } }));

        Assert.Contains("KernelActor", ex.Message);
        Assert.DoesNotContain("FFFFFFFF", ex.Message);
    }

    /// <summary>
    /// [LW-CONTAINER-VIEW-CLASSNAME-ACTIONS] Copy Addr on a row with no address of its own falls back to the object shown
    /// + the row's Offset. An actor row has no slot in the world -- its Offset 0 is "unknown" -- so that fallback would
    /// copy the world's own address; it copies nothing and says why. PersistentLevel, a real field, still copies its slot.
    /// </summary>
    [Fact]
    public async Task CopyAddr_OnAnActorRow_CopiesNothing_AndSaysWhy_WhilePersistentLevelCopiesItsSlot()
    {
        var (vm, platform) = MakeVm();
        await vm.StartFromWorldCommand.ExecuteAsync(null);

        await vm.CopyFieldAddressCommand.ExecuteAsync(vm.Fields.Single(f => f.Name == "KernelActor"));

        Assert.Null(platform.LastClipboard);   // not the world's own address
        Assert.StartsWith("⚠ Addr:", vm.StatusText);

        await vm.CopyFieldAddressCommand.ExecuteAsync(vm.Fields.Single(f => f.Name == "PersistentLevel"));

        Assert.Contains("603BB0D0", platform.LastClipboard);   // the world + 0x30
    }

    /// <summary>A successful Addr writes no status line of its own, so it must take down the refusal an earlier Addr put
    /// up, or that refusal stays and says the copy that worked did nothing.</summary>
    [Fact]
    public async Task CopyAddr_ThatCopies_TakesDownTheRefusalAnEarlierAddrPutUp()
    {
        var (vm, platform) = MakeVm();
        await vm.StartFromWorldCommand.ExecuteAsync(null);
        await vm.CopyFieldAddressCommand.ExecuteAsync(vm.Fields.Single(f => f.Name == "KernelActor"));
        Assert.StartsWith("⚠ Addr:", vm.StatusText);

        await vm.CopyFieldAddressCommand.ExecuteAsync(vm.Fields.Single(f => f.Name == "PersistentLevel"));

        Assert.Contains("603BB0D0", platform.LastClipboard);
        Assert.DoesNotContain("nothing done", vm.StatusText);
    }

    // ---------------------------------------------------------------------------------------------
    // [CEXML-HANDLE-HOP] 2026-12-11 A Locate path through a delegate binding (PUKEY GODDESS SHOT TRICK:
    // DrinkerStatus.OnUpdatedAlcohol, a multicast delegate's invocation list). The binding's slot is an
    // FWeakObjectPtr -- object index + serial -- so a chain that dereferences +D0 reads two ints as an
    // address and CE shows "??". The export must re-root at the object the binding points to, and say so.
    // ---------------------------------------------------------------------------------------------

    private const string PkWorld = "0x603BB0A0", PkGameState = "0x70000100", PkPlayerState = "0x70000200",
                         PkPawn = "0x70000300", PkDrinker = "0x70000400", PkBartenderOwner = "0x70000500",
                         PkTarget = "0x70000600";

    private sealed class HandlePathStub : StubDumpService
    {
        public override Task<GWorldPathResult> FindPathFromGWorldAsync(
            string target, string? objectAddr = null, int maxDepth = 5, CancellationToken ct = default,
            string rootKind = "gworld", bool deep = false, int containerDepth = 1)
            => Task.FromResult(new GWorldPathResult
            {
                Found = true, Status = "ok", RootAddr = PkWorld, RootName = "LV_Bar",
                TargetObj = PkTarget, TargetName = "DrinkerStatus_1", TargetClass = "BP_DrinkerStatus_C",
                Depth = 6,
                Steps = new List<GWorldPathStep>
                {
                    new() { From = PkWorld, To = PkGameState, FieldOffset = 0x1B0, FieldName = "GameState",
                            FieldType = "ObjectProperty", ToName = "GS_0", ToClass = "BP_GS_C" },
                    new() { From = PkGameState, To = PkPlayerState, FieldOffset = 0x2C0, FieldName = "PlayerArray",
                            FieldType = "ArrayProperty", InnerType = "ObjectProperty", ElementIndex = 0,
                            ToName = "PS_0", ToClass = "BP_PS_C" },
                    new() { From = PkPlayerState, To = PkPawn, FieldOffset = 0x320, FieldName = "PawnPrivate",
                            FieldType = "ObjectProperty", ToName = "Pawn_0", ToClass = "BP_Pawn_C" },
                    new() { From = PkPawn, To = PkDrinker, FieldOffset = 0x340, FieldName = "DrinkerStatus",
                            FieldType = "ObjectProperty", ToName = "DrinkerStatus_0", ToClass = "BP_DrinkerStatus_C" },
                    new() { From = PkDrinker, To = PkBartenderOwner, FieldOffset = 0xD0, FieldName = "OnUpdatedAlcohol",
                            FieldType = "ArrayProperty", InnerType = "MulticastInlineDelegateProperty",
                            ElementIndex = 0, ViaHandle = true, ToName = "BP_Bartender_C_0", ToClass = "BP_Bartender_C" },
                    new() { From = PkBartenderOwner, To = PkTarget, FieldOffset = 0xB8, FieldName = "Bartender",
                            FieldType = "ObjectProperty", ToName = "DrinkerStatus_1", ToClass = "BP_DrinkerStatus_C" },
                },
            });
    }

    private static (LiveWalkerViewModel vm, MockPlatformService platform, MockLoggingService log) MakeHandleVm()
    {
        var dump = new HandlePathStub();
        dump.RegisterStruct(PkTarget, new InstanceWalkResult
        {
            Address = PkTarget, Name = "DrinkerStatus_1", ClassName = "BP_DrinkerStatus_C",
            Fields = new List<LiveFieldValue>
            {
                new() { Name = "Alcohol", TypeName = "FloatProperty", Offset = 0x2C, Size = 4 },
            },
        });
        var platform = new MockPlatformService(Path.GetTempPath());
        var log = new MockLoggingService();
        var vm = new LiveWalkerViewModel(dump, log, platform) { GWorldLocateDepth = 7 };
        return (vm, platform, log);
    }

    [Fact]
    public async Task Locate_ThroughADelegateBinding_MarksThatCrumbAsAHandle()
    {
        var (vm, _, _) = MakeHandleVm();
        await vm.LocateInGWorldAsync(PkTarget, 0, null, stopAtParent: false, ct: TestContext.Current.CancellationToken);

        var hop = Assert.Single(vm.Breadcrumbs, b => b.FieldName == "OnUpdatedAlcohol");
        Assert.True(hop.IsHandleHop);
        Assert.Equal(PkBartenderOwner, hop.Address);
        Assert.All(vm.Breadcrumbs.Where(b => b.FieldName != "OnUpdatedAlcohol"), b => Assert.False(b.IsHandleHop));
    }

    /// <summary>The user's report, end to end: the copied table must not run a chain through +D0, must be rooted
    /// on the object the binding points to, keep the offsets below it, and say why it is session-only.</summary>
    [Fact]
    public async Task CopyCeXml_ThroughADelegateBinding_ReRootsAtItsTargetAndWarns()
    {
        var (vm, platform, log) = MakeHandleVm();
        await vm.LocateInGWorldAsync(PkTarget, 0, null, stopAtParent: false, ct: TestContext.Current.CancellationToken);

        await vm.ExportCeXmlCommand.ExecuteAsync(null);

        var xml = platform.LastClipboard;
        Assert.True(xml != null, $"export copied nothing - status='{vm.StatusText}' error='{vm.ErrorMessage}'");
        Assert.Contains(PkBartenderOwner[2..], xml, StringComparison.OrdinalIgnoreCase);
        Assert.DoesNotContain(PkWorld[2..], xml, StringComparison.OrdinalIgnoreCase);
        Assert.DoesNotContain(">D0<", xml, StringComparison.OrdinalIgnoreCase);
        Assert.DoesNotContain("+D0", xml, StringComparison.OrdinalIgnoreCase);
        Assert.DoesNotContain(">340<", xml, StringComparison.OrdinalIgnoreCase);
        // The hop below the root survives, and so does the leaf.
        Assert.True(xml.Contains("+B8", StringComparison.OrdinalIgnoreCase)
                    || xml.Contains(">B8<", StringComparison.OrdinalIgnoreCase), xml);
        Assert.Contains("+2C", xml, StringComparison.OrdinalIgnoreCase);

        Assert.Contains("OnUpdatedAlcohol", vm.StatusText, StringComparison.Ordinal);
        Assert.Contains("delegate binding", vm.StatusText, StringComparison.OrdinalIgnoreCase);
        var line = Assert.Single(log.Messages, m => m.Contains("re-anchored", StringComparison.Ordinal));
        Assert.Contains("OnUpdatedAlcohol", line, StringComparison.Ordinal);
    }

    [Fact]
    public async Task CeAaScript_ThroughADelegateBinding_RefusesTheGWorldWalk()
    {
        var (vm, platform, _) = MakeHandleVm();
        vm.SetEngineState(new EngineState { GWorldAddr = "0x4C8003" });
        await vm.LocateInGWorldAsync(PkTarget, 0, null, stopAtParent: false, ct: TestContext.Current.CancellationToken);

        await vm.GenerateCeAAScriptCommand.ExecuteAsync(null);

        Assert.Contains("not forward-walkable", vm.StatusText);
        var script = platform.LastClipboard;
        Assert.True(script != null, $"no script produced - status='{vm.StatusText}' error='{vm.ErrorMessage}'");
        Assert.DoesNotContain("4C8003", script, StringComparison.OrdinalIgnoreCase);
    }

    [Fact]
    public void Reanchor_RootsAtAHandleHop_AndTheGeneratorRefusesOneLeftInTheSpine()
    {
        var spine = new List<BreadcrumbItem>
        {
            new() { Address = "0x1000", Label = "GWorld", FieldName = "GWorld", FieldOffset = 0 },
            new() { Address = "0x2000", Label = "DrinkerStatus", FieldName = "DrinkerStatus", FieldOffset = 0x340,
                    IsPointerDeref = true },
            new() { Address = "0x3000", Label = "BP_Bartender_C_0", FieldName = "OnUpdatedAlcohol", FieldOffset = 0xD0,
                    IsPointerDeref = true, IsHandleHop = true },
            new() { Address = "0x4000", Label = "Bartender", FieldName = "Bartender", FieldOffset = 0xB8,
                    IsPointerDeref = true },
        };

        var ex = Assert.Throws<InvalidOperationException>(() =>
            CeXmlExportService.GenerateHierarchicalXml(
                "0x1000", "GWorld", spine,
                new List<LiveFieldValue> { new() { Name = "X", TypeName = "IntProperty", Offset = 4, Size = 4 } }));
        Assert.Contains("OnUpdatedAlcohol", ex.Message);

        var after = CeXmlExportService.AnchorAtLastUnchainableHop(spine);
        Assert.Equal(2, after.Count);
        Assert.Equal("0x3000", after[0].Address);
        Assert.Equal("Bartender", after[1].FieldName);
        Assert.Same(after, CeXmlExportService.AnchorAtLastUnchainableHop(after));
        Assert.Contains("OnUpdatedAlcohol", LiveWalkerViewModel.ReanchorNote(spine, after), StringComparison.Ordinal);
    }

    /// <summary>A manual drill through a weak field marks its crumb; a drill through an object field does not.</summary>
    [Theory]
    [InlineData("WeakObjectProperty", true)]
    [InlineData("DelegateProperty", true)]
    [InlineData("SoftObjectProperty", true)]
    [InlineData("ObjectProperty", false)]
    public async Task NavigatingAPointerRow_MarksAHandleByItsType(string typeName, bool handle)
    {
        var dump = new WorldStub();
        dump.RegisterStruct("0x4DCEFA80", new InstanceWalkResult
        {
            Address = "0x4DCEFA80", Name = "PersistentLevel", ClassName = "Level",
            Fields = new List<LiveFieldValue>
            {
                new() { Name = "Holder", TypeName = typeName, Offset = 0x58, Size = 8,
                        PtrAddress = "0x64AF9000", PtrName = "Held_0", PtrClassName = "Actor" },
            },
        });
        var vm = new LiveWalkerViewModel(dump, new MockLoggingService(), new MockPlatformService(Path.GetTempPath()));
        await vm.StartFromWorldCommand.ExecuteAsync(null);
        await vm.NavigateToFieldCommand.ExecuteAsync(Assert.Single(vm.Fields, f => f.Name == "PersistentLevel"));

        await vm.NavigateToFieldCommand.ExecuteAsync(Assert.Single(vm.Fields, f => f.Name == "Holder"));

        Assert.Equal("0x64AF9000", vm.Breadcrumbs[^1].Address);
        Assert.Equal(0x58, vm.Breadcrumbs[^1].FieldOffset);
        Assert.Equal(handle, vm.Breadcrumbs[^1].IsHandleHop);
        Assert.False(vm.Breadcrumbs[^2].IsHandleHop);
    }

    /// <summary>A TOptional's row says OptionalProperty whatever it wraps, so the DLL's mark decides: a set optional
    /// weak pointer is a handle, a set optional object pointer is not.</summary>
    [Theory]
    [InlineData(true)]
    [InlineData(false)]
    public async Task NavigatingAnOptionalRow_MarksAHandleByTheDllsMark(bool viaHandle)
    {
        var dump = new WorldStub();
        dump.RegisterStruct("0x4DCEFA80", new InstanceWalkResult
        {
            Address = "0x4DCEFA80", Name = "PersistentLevel", ClassName = "Level",
            Fields = new List<LiveFieldValue>
            {
                new() { Name = "Maybe", TypeName = "OptionalProperty", Offset = 0x58, Size = 12,
                        PtrAddress = "0x64AF9000", PtrName = "Held_0", PtrClassName = "Actor", PtrViaHandle = viaHandle },
            },
        });
        var vm = new LiveWalkerViewModel(dump, new MockLoggingService(), new MockPlatformService(Path.GetTempPath()));
        await vm.StartFromWorldCommand.ExecuteAsync(null);
        await vm.NavigateToFieldCommand.ExecuteAsync(Assert.Single(vm.Fields, f => f.Name == "PersistentLevel"));

        await vm.NavigateToFieldCommand.ExecuteAsync(Assert.Single(vm.Fields, f => f.Name == "Maybe"));

        Assert.Equal("0x64AF9000", vm.Breadcrumbs[^1].Address);
        Assert.Equal(viaHandle, vm.Breadcrumbs[^1].IsHandleHop);
    }
}
