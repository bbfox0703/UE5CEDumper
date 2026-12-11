using System.ComponentModel;
using UE5DumpUI.Core;
using UE5DumpUI.Models;
using UE5DumpUI.ViewModels;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// Tests for the REFUSAL banners in the Pointers panel and the controls they must switch off.
///
/// The DLL has one flag (<c>is_version_too_old</c>) covering two different refusals, split on the
/// version number: 400-410 = "UE 4.0-4.10, the right family but too old", and the sentinel 300 =
/// "positively identified as pre-UE4 (UE3), a different object model". They must never collapse
/// into one message, because the 4.10 text's remedy line ("set a UE version override") is
/// meaningless for UE3 — the override list has no value below 4.11 and no value at any version
/// would make UE3's absent structures appear.
///
/// Also pins the notification: <c>ShowVersionTooOldWarning</c> belongs in
/// <c>NotifyComputedProperties</c>, or the red banner never re-raises on an
/// <see cref="PointerPanelViewModel.Update"/> of an already-attached panel.
/// </summary>
public class PointerPanelVersionGateTests
{
    private sealed class StubPlatform : IPlatformService
    {
        public bool TryAcquireSingleInstance() => true;
        public void ReleaseSingleInstance() { }
        public string GetAppDataPath() => Path.GetTempPath();
        public string GetLogDirectoryPath() => Path.GetTempPath();
        public Task<bool> CopyToClipboardAsync(string text) => Task.FromResult(true);
        public Task RevealInExplorerAsync(string path) => Task.CompletedTask;
        public string GetMachineName() => "TESTHOST";
        public void CloseImeForWindow(IntPtr windowHandle) { }
        public Task<string?> ShowSaveFileDialogAsync(string defaultFileName, string filterName,
                                                     string filterExtension)
            => Task.FromResult<string?>(null);
    }

    private static PointerPanelViewModel NewVm() => new(new StubPlatform());

    /// <summary>A refused engine: no pointers, and the DLL says it skipped the scan.</summary>
    private static EngineState Refused(int ueVersion) => new()
    {
        UEVersion = ueVersion,
        VersionDetected = true,
        IsLowConfidence = false,
        IsVersionTooOld = true,
        GObjectsAddr = "0x0",
        GNamesAddr = "0x0",
        GWorldAddr = "0x0",
        GObjectsMethod = "not_found",
        GNamesMethod = "not_found",
        GWorldMethod = "not_found",
        ObjectCount = 0,
        // What the wire carries on a refusal: Aura's static default, because its detection never ran.
        ItemDetect = "undetected",
    };

    [Fact]
    public void PreUE4Sentinel_ShowsOnlyThePreUE4Banner()
    {
        var vm = NewVm();
        vm.Update(Refused(PointerPanelViewModel.PreUE4SentinelVersion));

        Assert.True(vm.ShowPreUE4Warning);
        Assert.False(vm.ShowVersionTooOldWarning);
    }

    [Fact]
    public void Ue410_ShowsOnlyTheTooOldBanner()
    {
        var vm = NewVm();
        vm.Update(Refused(410));

        Assert.True(vm.ShowVersionTooOldWarning);
        Assert.False(vm.ShowPreUE4Warning);
    }

    [Fact]
    public void SupportedVersion_ShowsNeitherBanner()
    {
        var vm = NewVm();
        vm.Update(new EngineState
        {
            UEVersion = 504,
            VersionDetected = false,     // the stripped-tag state a UE3 game also lands in
            IsLowConfidence = true,
            IsVersionTooOld = false,     // ...but NOT refused, so no banner
            ObjectCount = 12345,
        });

        Assert.False(vm.ShowVersionTooOldWarning);
        Assert.False(vm.ShowPreUE4Warning);
    }

    /// <summary>[VND13-B1] The scan ran and found the object array, but refused it: its objects keep ClassPrivate at
    /// +0x18 (Kingdom Hearts 3's licensee head). Nothing was skipped, so this is not IsVersionTooOld.</summary>
    private static EngineState HeadShifted(bool shifted = true) => new()
    {
        UEVersion = 417,
        VersionDetected = true,
        IsUObjectHeadShifted = shifted,
        GObjectsAddr = "0x0",
        GNamesAddr = "0x7FF600001000",
        GWorldAddr = "0x0",
        GObjectsMethod = "not_found",
        GNamesMethod = "aob",
        GWorldMethod = "not_found",
        ObjectCount = 0,
    };

    [Fact]
    public void ShiftedUObjectHead_ShowsItsBannerInsteadOfGObjectsNotFound()
    {
        var vm = NewVm();
        vm.Update(HeadShifted());

        Assert.True(vm.ShowUObjectHeadShiftedWarning);
        // "GObjects not found" and "all GObjects patterns failed" would send the user after a pattern; the array WAS
        // found.
        Assert.False(vm.ShowGObjectsWarning);
        Assert.False(vm.GObjectsAobAllFailed);
        // Extra Scan validates through the same class chain, so offering it promises a recovery that cannot happen.
        Assert.False(vm.ExtraScanOffered);
        Assert.False(vm.ShowVersionTooOldWarning);
        Assert.False(vm.ShowPreUE4Warning);
    }

    [Fact]
    public void GObjectsNotFound_WithoutAShiftedHead_KeepsTheUsualWarningAndExtraScan()
    {
        var vm = NewVm();
        vm.Update(HeadShifted(shifted: false));

        Assert.False(vm.ShowUObjectHeadShiftedWarning);
        Assert.True(vm.ShowGObjectsWarning);
        Assert.True(vm.ExtraScanOffered);
    }

    [Fact]
    public void PreUE4Sentinel_DoesNotAlsoClaimSparseDelegatesUnsupported()
    {
        // The sentinel is below every real version, so an unguarded "< 423" test would add a
        // redundant "sparse delegates unsupported" line next to the real explanation — implying
        // the rest of the panel is otherwise working.
        var vm = NewVm();
        vm.Update(Refused(PointerPanelViewModel.PreUE4SentinelVersion));

        Assert.False(vm.IsSparseDelegatesUnsupported);
    }

    [Fact]
    public void RealPreSparseVersion_StillClaimsSparseDelegatesUnsupported()
    {
        // Guards the >= 400 floor added for the sentinel from swallowing the genuine case.
        var vm = NewVm();
        vm.Update(new EngineState { UEVersion = 422, ObjectCount = 1 });

        Assert.True(vm.IsSparseDelegatesUnsupported);
    }

    [Theory]
    [InlineData(PointerPanelViewModel.PreUE4SentinelVersion)]
    [InlineData(410)]
    public void RefusedEngine_HidesExtraScan(int ueVersion)
    {
        // Extra Scan probes the same UE4/UE5 presets and the same hardcoded UObject::Class chain,
        // so on a refused engine it is a guaranteed no-op. Offering it would contradict the banner.
        var vm = NewVm();
        vm.Update(Refused(ueVersion));

        Assert.False(vm.CanExtraScan);
    }

    [Fact]
    public void MissingGObjectsOnSupportedEngine_StillOffersExtraScan()
    {
        // The recovery path that Extra Scan exists for must be unaffected.
        var vm = NewVm();
        vm.Update(new EngineState
        {
            UEVersion = 503,
            IsVersionTooOld = false,
            GObjectsAddr = "0x0",
            GWorldMethod = "not_found",
        });

        Assert.True(vm.CanExtraScan);
    }

    [Theory]
    [InlineData(PointerPanelViewModel.PreUE4SentinelVersion)]
    [InlineData(410)]
    public void RefusedEngine_SilencesEveryPerPointerFailureLine(int ueVersion)
    {
        // Without this guard a UE3 title shows "🔴 All AOB patterns failed" + "⚠ AOB failed —
        // found via not found" on GObjects, GNames and GWorld — after a scan that never ran.
        // Those lines are FALSE on a refused
        // engine (0 hits means 0 patterns TRIED) and they contradict the banner directly above,
        // which says every pointer is empty by design.
        var vm = NewVm();
        vm.Update(Refused(ueVersion));

        Assert.False(vm.GObjectsAobAllFailed);
        Assert.False(vm.GNamesAobAllFailed);
        Assert.False(vm.GWorldAobAllFailed);
        Assert.False(vm.ShowGObjectsWarning);
        Assert.False(vm.ShowGNamesWarning);
        Assert.False(vm.ShowGWorldWarning);
        Assert.False(vm.IsGEngineNotFound);
        // The Sparse card must stay silent too — neither "unsupported" nor "AOB not found".
        Assert.False(vm.IsSparseDelegatesUnsupported);
        Assert.False(vm.IsSparseDelegatesNotFound);
    }

    [Theory]
    [InlineData(PointerPanelViewModel.PreUE4SentinelVersion)]
    [InlineData(410)]
    public void RefusedEngine_ShowsNoStrideGuess(int ueVersion)
    {
        // [REFUSED-STRIDE-NOTICE] On a refused engine (IS Defense, UE 4.10.2) the top bar must not say the
        // object-array stride was not detected and "the default is in use" under the refusal banner. No scan ran,
        // so no stride was guessed and nothing was read with one; the "undetected" on the wire is only the value
        // Aura starts with. The dump stamp shares the rule, so it must not call the stride untrusted either.
        var state = Refused(ueVersion);
        var vm = NewVm();
        vm.Update(state);

        Assert.False(vm.ShowStrideGuessBadge);
        Assert.False(state.ItemStrideUntrusted);
    }

    [Fact]
    public void GenuineAobFailureOnSupportedEngine_StillReportsIt()
    {
        // The counterpart: on a supported engine a real 0-hit sweep must still say so, or the
        // guard above would have silenced the one honest diagnostic the panel has.
        var vm = NewVm();
        vm.Update(new EngineState
        {
            UEVersion = 504,
            IsVersionTooOld = false,
            GObjectsAddr = "0x0",
            GNamesAddr = "0x0",
            GObjectsMethod = "not_found",
            GNamesMethod = "not_found",
            GWorldMethod = "not_found",
            GEngineMethod = "not_found",
            GObjectsPatternsHit = 0,
            GNamesPatternsHit = 0,
            GWorldPatternsHit = 0,
        });

        Assert.True(vm.GObjectsAobAllFailed);
        Assert.True(vm.GNamesAobAllFailed);
        Assert.True(vm.GWorldAobAllFailed);
        Assert.True(vm.ShowGObjectsWarning);
        Assert.True(vm.ShowGWorldWarning);
        Assert.True(vm.IsGEngineNotFound);
    }

    [Fact]
    public void Update_RaisesChangeNotificationForBothBanners()
    {
        // Guard for the OnPropertyChanged: without it an already-attached
        // panel keeps showing the pre-Update value and the banner never appears.
        var vm = NewVm();
        var raised = new List<string>();
        ((INotifyPropertyChanged)vm).PropertyChanged += (_, e) =>
        {
            if (e.PropertyName != null) raised.Add(e.PropertyName);
        };

        vm.Update(Refused(PointerPanelViewModel.PreUE4SentinelVersion));

        Assert.Contains(nameof(PointerPanelViewModel.ShowVersionTooOldWarning), raised);
        Assert.Contains(nameof(PointerPanelViewModel.ShowPreUE4Warning), raised);
    }

    [Fact]
    public void SentinelMatchesTheDllConstant()
    {
        // Mirrors Grimoire::PRE_UE4_SENTINEL_VERSION. If the DLL's value ever moves, this is the
        // canary — the two are compared only by this number, there is no shared header.
        Assert.Equal(300, PointerPanelViewModel.PreUE4SentinelVersion);
    }

    // ══ [UE-OVERRIDE-411] The override reaches the support floor ══════════════════════════════
    //
    // The too-old banner tells the user to set an override when the detection is wrong, and the
    // DLL accepts every version from its support floor up. The list stopped at 4.18, so a 4.11-4.17
    // title had nothing to pick. The floor is read from the DLL's own header, never typed here.

    private static int GrimoireConstant(string name)
    {
        var d = new DirectoryInfo(AppContext.BaseDirectory);
        while (d != null && !File.Exists(Path.Combine(d.FullName, "build.ps1"))) d = d.Parent;
        string grimoire = File.ReadAllText(Path.Combine(
            d?.FullName ?? throw new DirectoryNotFoundException("repo root"), "dll", "src", "Grimoire.h"));
        var m = System.Text.RegularExpressions.Regex.Match(grimoire,
            @"constexpr\s+uint32_t\s+" + name + @"\s*=\s*(\d+)\s*;");
        Assert.True(m.Success, $"{name} not found in Grimoire.h");
        return int.Parse(m.Groups[1].Value);
    }

    private static int DllSupportFloor() => GrimoireConstant("MIN_SUPPORTED_UE_VERSION");

    /// <summary>The newest UE5 version the DLL reads and accepts as an override, from its own header.</summary>
    private static int DllUe5Ceiling() => 500 + GrimoireConstant("UE_MAX_UE5_MINOR");

    private static List<int> OverrideVersions()
        => PointerPanelViewModel.UeVersionOverrideOptions.Where(o => o != "Auto")
            .Select(PointerPanelViewModel.LabelToVersion).ToList();

    // [UI-TEXT-AUDIT-2026-11-18] A version the DLL refuses changes nothing in the game, so the ComboBox goes back
    // to the choice still in force instead of showing the refused one under the error.
    private sealed class RefusingOverride : StubDumpService
    {
        public readonly List<int> Sent = new();
        public override Task<EngineState> SetUeVersionOverrideAsync(int version, bool persist = true,
                                                                    CancellationToken ct = default)
        {
            Sent.Add(version);
            return Task.FromException<EngineState>(new InvalidOperationException(
                "DLL error: UE 4.17 does not fit this game. The override was not applied."));
        }
    }

    [Theory]
    [InlineData(false, "Auto")]
    [InlineData(true, "UE 4.27")]
    public void ARefusedOverride_ShowsTheChoiceStillInForce(bool overridden, string inForce)
    {
        var dump = new RefusingOverride();
        var vm = new PointerPanelViewModel(new StubPlatform(), dump);
        vm.Update(overridden ? Overridden(427)
                             : new EngineState { UEVersion = 427, VersionDetected = true, ObjectCount = 1 });
        Assert.Equal(inForce, vm.SelectedUeVersionOverride);

        vm.SelectedUeVersionOverride = "UE 4.17";

        Assert.Equal(new[] { 417 }, dump.Sent);
        Assert.Contains("does not fit this game", vm.ErrorMessage);   // the refusal is shown...
        Assert.Equal(inForce, vm.SelectedUeVersionOverride);           // ...over the choice the DLL kept
    }

    [Fact]
    public void OverrideList_StartsAtTheDllSupportFloor()
    {
        int floor = DllSupportFloor();
        Assert.Equal(floor, OverrideVersions().Min());
    }

    [Fact]
    public void OverrideList_OffersEveryUe4MinorFromTheFloor_InOrder()
    {
        int floor = DllSupportFloor();
        var ue4 = OverrideVersions().Where(v => v < 500).ToList();
        Assert.Equal(Enumerable.Range(floor, 427 - floor + 1), ue4);
    }

    /// <summary>[VND9-05] The list ends at the newest UE5 version the DLL reads and accepts, and offers every UE5 minor
    /// up to it. The ceiling is read from the DLL's header, so the next one cannot leave the list behind again.</summary>
    [Fact]
    public void OverrideList_EndsAtTheDllsNewestEngineWithEveryUe5Minor()
    {
        int ceiling = DllUe5Ceiling();
        var versions = OverrideVersions();
        Assert.Equal(ceiling, versions[^1]);
        for (int v = 500; v <= ceiling; v++) Assert.Contains(v, versions);
    }

    [Fact]
    public void OverrideList_KeepsAutoFirstAndEveryLabelRoundTrips()
    {
        Assert.Equal("Auto", PointerPanelViewModel.UeVersionOverrideOptions[0]);
        foreach (string label in PointerPanelViewModel.UeVersionOverrideOptions.Skip(1))
            Assert.Equal(label, PointerPanelViewModel.VersionToLabel(PointerPanelViewModel.LabelToVersion(label)));
    }

    private sealed class OverrideRecorder : StubDumpService
    {
        public readonly List<int> Sent = new();
        public override Task<EngineState> SetUeVersionOverrideAsync(int version, bool persist = true,
                                                                    CancellationToken ct = default)
        {
            Sent.Add(version);
            return Task.FromResult(new EngineState { UEVersion = version, IsUserOverride = true, ObjectCount = 1 });
        }
    }

    [Fact]
    public void ChoosingUe411_SendsItAndShowsItBack()
    {
        var dump = new OverrideRecorder();
        var vm = new PointerPanelViewModel(new StubPlatform(), dump);
        vm.Update(new EngineState { UEVersion = 504, ObjectCount = 1 });

        vm.SelectedUeVersionOverride = "UE 4.11";

        Assert.Equal(new[] { 411 }, dump.Sent);
        Assert.Equal("UE 4.11", vm.SelectedUeVersionOverride);
        Assert.Contains(vm.SelectedUeVersionOverride, PointerPanelViewModel.UeVersionOverrideOptions);
    }

    // ══ [UE-OVERRIDE-HINT-AUTO] Auto, chosen over an override ════════════════════════════════════
    //
    // Auto must not clear only the DLL's override flag and keep the overridden version, which the panel would then show
    // unbadged, as if detected. The DLL hands back the detection on record at once; with none to hand back, the
    // override's version stays in force until the next launch, the DLL keeps calling it an override, and get_pointers
    // says Auto is pending. The ComboBox shows the user's choice; the badge shows what is in force.

    private sealed class AutoRecorder : StubDumpService
    {
        private readonly EngineState _reply;
        public readonly List<int> Sent = new();
        public AutoRecorder(EngineState reply) => _reply = reply;
        public override Task<EngineState> SetUeVersionOverrideAsync(int version, bool persist = true,
                                                                    CancellationToken ct = default)
        {
            Sent.Add(version);
            return Task.FromResult(_reply);
        }
    }

    private static EngineState Overridden(int ueVersion) => new()
    {
        UEVersion = ueVersion, VersionDetected = true, IsUserOverride = true, ObjectCount = 1,
    };

    private static EngineState AutoPending(int ueVersion) => new()
    {
        UEVersion = ueVersion, VersionDetected = true, IsUserOverride = true, IsAutoPending = true, ObjectCount = 1,
    };

    [Fact]
    public void Auto_WithADetectionOnRecord_ShowsItAsDetected()
    {
        var dump = new AutoRecorder(new EngineState { UEVersion = 504, VersionDetected = true, ObjectCount = 1 });
        var vm = new PointerPanelViewModel(new StubPlatform(), dump);
        vm.Update(Overridden(427));
        Assert.Equal("UE 4.27", vm.SelectedUeVersionOverride);

        vm.SelectedUeVersionOverride = "Auto";

        Assert.Equal(new[] { 0 }, dump.Sent);
        Assert.Equal(504, vm.UeVersion);
        Assert.Equal("Auto", vm.SelectedUeVersionOverride);
        Assert.True(vm.ShowVersionDetectedBadge);
        Assert.False(vm.ShowUserOverrideBadge);
        Assert.False(vm.ShowAutoPendingNote);
    }

    [Fact]
    public void Auto_WithNoDetectionOnRecord_KeepsAutoChosenAndSaysWhenItApplies()
    {
        var dump = new AutoRecorder(AutoPending(427));
        var vm = new PointerPanelViewModel(new StubPlatform(), dump);
        vm.Update(Overridden(427));

        vm.SelectedUeVersionOverride = "Auto";

        Assert.Equal("Auto", vm.SelectedUeVersionOverride);   // not snapped back to "UE 4.27"
        Assert.True(vm.ShowAutoPendingNote);
        Assert.True(vm.ShowUserOverrideBadge);                // the version in force is still the override's...
        Assert.False(vm.ShowVersionDetectedBadge);            // ...and is never shown as detected
        Assert.False(vm.ShowLowConfidenceWarning);
    }

    [Fact]
    public void Reconnect_WhileAutoIsPending_ShowsAutoAndTheNote()
    {
        var vm = NewVm();
        vm.Update(AutoPending(427));

        Assert.Equal("Auto", vm.SelectedUeVersionOverride);
        Assert.True(vm.ShowAutoPendingNote);
        Assert.True(vm.ShowUserOverrideBadge);
    }

    [Fact]
    public void AnOverrideInForce_IsShownAsTheOverride_WithNoPendingNote()
    {
        var vm = NewVm();
        vm.Update(Overridden(427));

        Assert.Equal("UE 4.27", vm.SelectedUeVersionOverride);
        Assert.False(vm.ShowAutoPendingNote);
    }

    [Fact]
    public void Update_RaisesTheAutoPendingNote()
    {
        var vm = NewVm();
        var raised = new List<string>();
        ((INotifyPropertyChanged)vm).PropertyChanged += (_, e) =>
        {
            if (e.PropertyName != null) raised.Add(e.PropertyName);
        };

        vm.Update(AutoPending(427));

        Assert.Contains(nameof(PointerPanelViewModel.ShowAutoPendingNote), raised);
    }

    // ══ [OVERRIDE-REVIEW2-LOWS] An override this game's UFunctions contradict ═════════════════════
    //
    // The DLL refuses such a pick while a scan has measured the UFunction tail. One saved without that check, or chosen
    // before any scan, is applied at every launch anyway, and the vote that measures the contradiction would say so in
    // the log alone. get_pointers says it (override_contradicted), and the panel shows it beside the override badge.

    private static EngineState Contradicted(int ueVersion) => new()
    {
        UEVersion = ueVersion, VersionDetected = true, IsUserOverride = true, IsOverrideContradicted = true,
        ObjectCount = 1,
    };

    [Fact]
    public void AContradictedOverride_ShowsTheNoteBesideTheBadge()
    {
        var vm = NewVm();
        vm.Update(Contradicted(417));

        Assert.True(vm.ShowOverrideContradictedNote);
        Assert.True(vm.ShowUserOverrideBadge);
        Assert.Equal("UE 4.17", vm.SelectedUeVersionOverride);
    }

    [Fact]
    public void AFittingOverride_ShowsNoNote()
    {
        var vm = NewVm();
        vm.Update(Overridden(418));

        Assert.False(vm.ShowOverrideContradictedNote);
    }

    [Fact]
    public void ADetectedVersion_NeverShowsTheNote()
    {
        // The note tells the user to choose Auto or another version; with no override in force there is none to take
        // back. The DLL never sends the flag without an override -- this holds the panel to it as well.
        var vm = NewVm();
        vm.Update(new EngineState
        {
            UEVersion = 417, VersionDetected = true, IsOverrideContradicted = true, ObjectCount = 1,
        });

        Assert.False(vm.ShowOverrideContradictedNote);
    }

    [Fact]
    public void AutoPending_ShowsItsOwnNote_NotTheContradiction()
    {
        // Auto is already chosen and waits for the next launch: telling the user to choose Auto again would contradict
        // the pending note beside it.
        var vm = NewVm();
        vm.Update(new EngineState
        {
            UEVersion = 417, VersionDetected = true, IsUserOverride = true, IsAutoPending = true,
            IsOverrideContradicted = true, ObjectCount = 1,
        });

        Assert.True(vm.ShowAutoPendingNote);
        Assert.False(vm.ShowOverrideContradictedNote);
    }

    [Fact]
    public void Auto_RestoringTheDetection_TakesTheNoteAway()
    {
        var dump = new AutoRecorder(new EngineState { UEVersion = 418, VersionDetected = true, ObjectCount = 1 });
        var vm = new PointerPanelViewModel(new StubPlatform(), dump);
        vm.Update(Contradicted(417));
        Assert.True(vm.ShowOverrideContradictedNote);

        vm.SelectedUeVersionOverride = "Auto";

        Assert.Equal(new[] { 0 }, dump.Sent);
        Assert.False(vm.ShowOverrideContradictedNote);
        Assert.True(vm.ShowVersionDetectedBadge);
    }

    [Fact]
    public void Update_RaisesTheOverrideContradictedNote()
    {
        var vm = NewVm();
        var raised = new List<string>();
        ((INotifyPropertyChanged)vm).PropertyChanged += (_, e) =>
        {
            if (e.PropertyName != null) raised.Add(e.PropertyName);
        };

        vm.Update(Contradicted(417));

        Assert.Contains(nameof(PointerPanelViewModel.ShowOverrideContradictedNote), raised);
    }

    [Fact]
    public void ThePanel_ShowsTheContradictionBesideTheOverrideBadge()
    {
        var doc = System.Xml.Linq.XDocument.Load(
            NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/Views/PointerPanel.axaml"));
        string? Attr(System.Xml.Linq.XElement e, string name) => e.Attribute(name)?.Value;
        var blocks = doc.Descendants().Where(e => e.Name.LocalName == "TextBlock").ToList();

        var badge = blocks.Single(e => Attr(e, "IsVisible") == "{Binding ShowUserOverrideBadge}");
        var beside = badge.ElementsAfterSelf().FirstOrDefault();
        Assert.NotNull(beside);
        Assert.Equal("{Binding ShowOverrideContradictedNote}", Attr(beside!, "IsVisible"));
        Assert.Equal("{StaticResource str.Pointers.VersionOverrideContradictedBadge}", Attr(beside!, "Text"));
        Assert.Equal("{StaticResource str.Pointers.VersionOverrideContradictedText}", Attr(beside!, "ToolTip.Tip"));

        // ...and the full text under the version row, as the low-confidence warning has.
        Assert.Contains(blocks, e => Attr(e, "IsVisible") == "{Binding ShowOverrideContradictedNote}"
                                     && Attr(e, "Text") == "{StaticResource str.Pointers.VersionOverrideContradictedText}"
                                     && Attr(e, "TextWrapping") == "Wrap");
    }
}
