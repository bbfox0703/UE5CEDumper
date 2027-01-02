using System.Collections.ObjectModel;
using System.IO;
using System.Globalization;
using System.Linq;
using System.Text;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using UE5DumpUI.Core;
using UE5DumpUI.Helpers;
using UE5DumpUI.Models;
using UE5DumpUI.Services;

namespace UE5DumpUI.ViewModels;

/// <summary>
/// ViewModel for the Teleport panel — universal BugIt-style teleport: 3 marker
/// slots (save/recall), cursor teleport for 2.5D/45° games, BugItGo interop,
/// and one-click CE Lua / .CT export. All work runs DLL-side (Wirbel module via
/// the teleport_* pipe commands); this VM is a thin async client.
/// Full contract: docs/teleport-spec.md §9.
/// </summary>
public partial class TeleportViewModel : ViewModelBase, IDisposable
{
    private readonly IDumpService _dump;
    private readonly ILoggingService _log;
    private readonly IPlatformService _platform;
    private readonly IAobMakerBridge? _aobMaker;
    private readonly IGlobalHotkeyService? _globalHotkeys;
    // Shared experimental-features opt-in (System-tab checkbox). Gates the three
    // trainer-flavoured cards added after v1817 — Keep Foreground, Fly, Standalone
    // trainer export — plus their split-out hotkey card. Null in headless tests.
    private readonly IExperimentalGate? _experimentalGate;
    private readonly IAiWriteBlockGate? _aiWriteBlock;
    private readonly TeleportHotkeyStore? _hotkeyStore;
    private IGlobalHotkeyRegistration? _cursorHotkey;
    // Live marker-hotkey registrations + the persisted combos, both keyed by
    // action id ("save0".."recall2"). A registration keeps the combo it holds: a
    // re-bind compares against it, since the OS refuses a combo we already hold.
    private readonly Dictionary<string, (IGlobalHotkeyRegistration Registration, TeleportHotkeyBinding Binding)>
        _markerHotkeys = new();
    private readonly Dictionary<string, TeleportHotkeyBinding> _bindings = new(StringComparer.Ordinal);

    // Hotkeys belonging to the experimental-gated cards (Keep Foreground / Fly).
    // These live in ExperimentalHotkeyRows (own card) and stay UNregistered until
    // the experimental gate is enabled. "foreground_off" is the emergency cursor-lock
    // release — user chose to tear the features down on disable rather than strand it.
    private static readonly HashSet<string> s_experimentalHotkeyIds =
        new(StringComparer.Ordinal) { "foreground_on", "foreground_off", "fly_toggle", "seethrough_toggle" };
    private Avalonia.Threading.DispatcherTimer? _autoTimer;
    private int _autoTick;
    // Re-entrancy guard: the 500ms DispatcherTimer keeps firing even while a tick
    // is still awaiting its pipe round-trip. If a long pipe op is hogging the DLL's
    // single-threaded dispatch loop (e.g. a Copy CE XML drilldown emitting 100k+
    // lines), back-to-back ticks would pile up get_pose requests that all drain in
    // a burst. Skip a tick whenever the previous one hasn't finished.
    private bool _autoTickBusy;
    private bool _disposed;
    // Latest engine state (for GWorld AOB / module) — needed to bake a standalone
    // trainer .CT. Pushed by MainWindowViewModel on connect / rescan.
    private Models.EngineState? _engineState;

    // CE address-list group nodes the AOBMaker push nests records under, so the many
    // pushed scripts collapse into two folders instead of littering the root. The
    // DLL-mailbox scripts (Teleport / Movement / Fly) and the no-DLL standalone
    // trainer are kept in SEPARATE groups. (Needs an AOBMaker plugin that handles the
    // `group` field; older builds ignore it and land the records at root.)
    // ⛔ DO NOT LOCALIZE: the plugin finds-or-creates a group BY NAME, so a translated name would start a second
    // folder in a table the user already has. [I18N-READINESS-2026-11-04]
    private const string CeGroupDll = "UE5CEDumper (DLL)";
    private const string CeGroupTrainer = "UE5CEDumper (no-DLL trainer)";

    public TeleportViewModel(IDumpService dump, ILoggingService log, IPlatformService platform,
        IAobMakerBridge? aobMaker = null, IGlobalHotkeyService? globalHotkeys = null,
        IExperimentalGate? experimentalGate = null,
        CoordinateLibraryStore? coordStore = null,
        IAiWriteBlockGate? aiWriteBlock = null)
    {
        _dump = dump;
        _log = log;
        _platform = platform;
        _aobMaker = aobMaker;
        _globalHotkeys = globalHotkeys;
        _experimentalGate = experimentalGate;
        _coordStore = coordStore;
        _aiWriteBlock = aiWriteBlock;
        if (_aiWriteBlock != null) _aiWriteBlock.Changed += OnAiWriteBlockChanged;
        _coordFilterMemory = new KeywordSearchMemory(
            () => (CoordFilterText, CoordResults.Count > 0));
        CoordGroups.Add(CoordAllGroups);
        for (int i = 0; i < 3; i++)
            Markers.Add(new TeleportMarkerRow { Slot = i });

        // Hotkey rows, one per ActionId (BugItGo's Force stays UI-button only).
        // Adding a row here is all it takes — capture, persistence and registration are generic over
        // ActionId; OnMarkerHotkeyPressed routes the id to the right command.
        for (int i = 0; i < 3; i++)
            HotkeyRows.Add(new TeleportHotkeyRow { ActionId = $"save{i}", DisplayName = $"Save marker {i + 1}",
                Hint = $"Save the current position into marker slot {i + 1}." });
        for (int i = 0; i < 3; i++)
            HotkeyRows.Add(new TeleportHotkeyRow { ActionId = $"recall{i}", DisplayName = $"Recall marker {i + 1}",
                Hint = $"Teleport back to marker slot {i + 1}." });
        HotkeyRows.Add(new TeleportHotkeyRow { ActionId = "recall_last",  DisplayName = "Recall last",
            Hint = "Undo the last teleport — return to the position from just before it." });
        HotkeyRows.Add(new TeleportHotkeyRow { ActionId = "bugit",        DisplayName = "Copy BugItGo",
            Hint = "Copy the current position as a 'BugItGo X Y Z' string to the clipboard (never a parent-relative read)." });
        HotkeyRows.Add(new TeleportHotkeyRow { ActionId = "bugitgo",      DisplayName = "Run BugItGo",
            Hint = "Teleport to the coordinates in the BugItGo field (filled by Copy BugItGo, or pasted)." });
        HotkeyRows.Add(new TeleportHotkeyRow { ActionId = "debugcam_on",  DisplayName = "Debug cam ON",
            Hint = "Turn the free-fly Debug Camera ON." });
        HotkeyRows.Add(new TeleportHotkeyRow { ActionId = "debugcam_off", DisplayName = "Debug cam OFF",
            Hint = "Turn the Debug Camera OFF (return to the player view)." });
        HotkeyRows.Add(new TeleportHotkeyRow { ActionId = "godmode_on",   DisplayName = "God Mode ON",
            Hint = "Turn God Mode ON (force damage immunity on the player pawn)." });
        HotkeyRows.Add(new TeleportHotkeyRow { ActionId = "godmode_off",  DisplayName = "God Mode OFF",
            Hint = "Turn God Mode OFF." });
        HotkeyRows.Add(new TeleportHotkeyRow { ActionId = "superjump_toggle", DisplayName = "Super Jump toggle",
            Hint = "Toggle Super Jump on/off (hold a high JumpZVelocity from the slider)." });
        HotkeyRows.Add(new TeleportHotkeyRow { ActionId = "movespeed_toggle", DisplayName = "Move Speed toggle",
            Hint = "Toggle the Move Speed override on/off (apply the slider %, or restore)." });
        HotkeyRows.Add(new TeleportHotkeyRow { ActionId = "gravity_toggle",   DisplayName = "Gravity toggle",
            Hint = "Toggle the Gravity (GravityScale) override on/off." });
        HotkeyRows.Add(new TeleportHotkeyRow { ActionId = "gravdir_toggle",   DisplayName = "Gravity Dir toggle",
            Hint = "Toggle the Gravity Direction override on/off (UE5.3+)." });
        // Experimental-gated hotkeys live in their own collection + card (below).
        ExperimentalHotkeyRows.Add(new TeleportHotkeyRow { ActionId = "fly_toggle", DisplayName = "Fly toggle",
            Hint = "Toggle Fly (no-gravity 3D flight) on/off. While flying, use the selected keyboard preset to move." });
        ExperimentalHotkeyRows.Add(new TeleportHotkeyRow { ActionId = "seethrough_toggle", DisplayName = "See-through toggle",
            Hint = "Toggle See-through occluders on/off (hide the nearest non-Pawn object blocking the camera→player line)." });
        HotkeyRows.Add(new TeleportHotkeyRow { ActionId = "pov_get",      DisplayName = "Get POV",
            Hint = "Read the current camera POV (location / rotation / FOV)." });
        HotkeyRows.Add(new TeleportHotkeyRow { ActionId = "relative",     DisplayName = "TP facing dir",
            Hint = "Teleport along the pawn's facing direction by the set distance." });
        HotkeyRows.Add(new TeleportHotkeyRow { ActionId = "coords",       DisplayName = "TP to coords",
            Hint = "Teleport to the entered X / Y / Z coordinates." });
        HotkeyRows.Add(new TeleportHotkeyRow { ActionId = "cursor_on",    DisplayName = "Cursor ON",
            Hint = "Force the mouse cursor ON (bShowMouseCursor = true)." });
        HotkeyRows.Add(new TeleportHotkeyRow { ActionId = "cursor_off",   DisplayName = "Cursor OFF",
            Hint = "Force the mouse cursor OFF." });
        ExperimentalHotkeyRows.Add(new TeleportHotkeyRow { ActionId = "foreground_on", DisplayName = "Keep Foreground ON",
            Hint = "Turn Keep Foreground ON (game never idles/pauses when backgrounded)." });
        ExperimentalHotkeyRows.Add(new TeleportHotkeyRow { ActionId = "foreground_off", DisplayName = "Keep Foreground OFF",
            Hint = "Emergency OFF for Keep Foreground — binds a global key so you can release the "
                 + "cursor lock even when the mouse is trapped in the game window." });

        if (_globalHotkeys != null)
        {
            _hotkeyStore = new TeleportHotkeyStore(platform);
            LoadAndRegisterHotkeys();
        }
        // Subscribe regardless of the hotkey service — the gate also drives card
        // visibility (ExperimentalEnabled / ShowExperimentalHotkeys).
        if (_experimentalGate != null)
            _experimentalGate.Changed += OnExperimentalGateChanged;
    }

    /// <summary>Raised when the user clicks "Locate in GWorld" on the Current Pose
    /// card — carries the player pawn address. MainWindowViewModel switches to the
    /// Live Walker and runs LocateInGWorldAsync (goto + select that exact pawn).</summary>
    public event Action<string>? LocateInGWorld;

    /// <summary>Engine-rooted counterpart of <see cref="LocateInGWorld"/> (path search
    /// rooted at the live UGameEngine). NOTE: a pawn is a world actor and usually lives
    /// below GWorld, so this is typically unreachable — provided for parity.</summary>
    public event Action<string>? LocateInGameEngine;

    /// <summary>Raised when the user clicks one of the per-vector "Locate in GWorld"
    /// buttons (position / velocity) — carries (ownerAddr, fieldOffset, fieldName) of
    /// the FVector field. MainWindowViewModel switches to the Live Walker and runs
    /// LocateInGWorldAsync so the path lands on the exact vector field (the same
    /// value-landing handoff Value Search uses), not just the owning component.</summary>
    public event Action<string, int, string>? LocateValueInGWorld;

    /// <summary>Whether global teleport hotkeys can be offered (a hotkey service
    /// was supplied — false in headless tests).</summary>
    public bool CanBindCursorHotkey => _globalHotkeys != null;

    /// <summary>Per-action marker hotkey rows shown in the panel.</summary>
    public ObservableCollection<TeleportHotkeyRow> HotkeyRows { get; } = new();

    /// <summary>Hotkeys for the experimental-gated cards (Keep Foreground / Fly),
    /// shown in their own card and registered while <see cref="ExperimentalEnabled"/>, and after an
    /// untick until its teardown has turned off what they drive.</summary>
    public ObservableCollection<TeleportHotkeyRow> ExperimentalHotkeyRows { get; } = new();

    /// <summary>All hotkey rows (both cards) — capture / registration / conflict-warning
    /// logic is generic over the union; only the UI splits them into two lists.</summary>
    private IEnumerable<TeleportHotkeyRow> AllHotkeyRows => HotkeyRows.Concat(ExperimentalHotkeyRows);

    /// <summary>True when the experimental-features opt-in is on. Gates the Keep
    /// Foreground / Fly / Standalone-trainer cards (bound in XAML). Backed by the
    /// shared <see cref="IExperimentalGate"/>; updates live via its Changed event.</summary>
    public bool ExperimentalEnabled => _experimentalGate?.IsEnabled ?? false;

    /// <summary>The split-out experimental hotkey card shows only when a hotkey
    /// service exists AND the experimental gate is on.</summary>
    public bool ShowExperimentalHotkeys => CanBindCursorHotkey && ExperimentalEnabled;

    /// <summary>The row currently capturing a key combo (null when idle). The
    /// panel code-behind feeds KeyDown here while non-null.</summary>
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(IsCapturingHotkey))]
    private TeleportHotkeyRow? _capturingRow;

    public bool IsCapturingHotkey => CapturingRow != null;

    /// <summary>"Save marker 1 fired @ 19:48:50" — last time any global teleport
    /// hotkey triggered, so the user can confirm the hotkey is live.</summary>
    [ObservableProperty] private string _lastHotkeyFired = "";

    // ── Connection gating ──────────────────────────────────────────────
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(CanOperate))]
    [NotifyPropertyChangedFor(nameof(CanRecallLast))]
    [NotifyPropertyChangedFor(nameof(CanExportTrainer))]
    private bool _isConnected;

    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(CanOperate))]
    [NotifyPropertyChangedFor(nameof(CanRecallLast))]
    private bool _isBusy;

    /// <summary>Buttons are live only when connected and no op is in flight.</summary>
    public bool CanOperate => IsConnected && !IsBusy;

    [ObservableProperty] private string _statusText = "Not connected";

    // ── Standalone trainer export (no-DLL CE Lua .CT via AOBMaker) ──────
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(CanExportTrainer))]
    [NotifyPropertyChangedFor(nameof(AobMakerNote))]
    private bool _isAobMakerAvailable;

    /// <summary>Export is offered only when connected AND the AOBMaker plugin is
    /// reachable (it's the delivery channel — no clipboard fallback by design).</summary>
    public bool CanExportTrainer => IsConnected && IsAobMakerAvailable;

    public string AobMakerNote => IsAobMakerAvailable
        ? "AOBMaker connected — the standalone trainer will be pushed straight into CE."
        : AobMakerUnavailable.Text(_aobMaker) + ".";   // [W1-PIPEBUSY-STATUS] busy ≠ "start Cheat Engine"

    /// <summary>Push the latest engine state (GWorld AOB / module) for trainer bake.</summary>
    public void SetEngineState(Models.EngineState state)
    {
        _engineState = state;
        // [MCP-WRITE-GRANTS-2026-11-14] The holders poll needs a DLL that answers get_holds. The engine state is where
        // its build is first known, and it comes after the connect, or again on a rescan.
        _holdsSupported = state.DllBuildNumber >= Constants.HoldsMinDllBuild;
        if (!_holdsSupported) _holdsTimer?.Stop();
        else if (IsConnected) StartHoldsPoll();
    }

    /// <summary>[R7-S12] Publish what a probe or a push on the shared bridge learned -- this panel's own, or the toolbar
    /// ⟳'s: set the flag and repaint the note even when the flag is unchanged, since the reason behind "not reachable"
    /// may have moved (absent -> busy).</summary>
    public void ApplyAobMakerProbe(bool available)
    {
        IsAobMakerAvailable = available;
        OnPropertyChanged(nameof(AobMakerNote));
        AobMakerProbed?.Invoke(available);
    }

    /// <summary>[PROPSEARCH-FREEZE-STALE-AOBMAKER] Every answer <see cref="ApplyAobMakerProbe"/> applies, changed or not,
    /// for the toolbar chip: the flag raises only on a change, so a probe that confirmed it reached nobody else.</summary>
    public event Action<bool>? AobMakerProbed;

    /// <summary>Probe AOBMaker availability (the delivery channel for trainer export).</summary>
    public async Task CheckAobMakerAsync()
    {
        if (_aobMaker == null) return;
        bool ok;
        try { ok = await _aobMaker.CheckAvailabilityAsync(); }
        catch { ok = false; }
        // [W1-PIPEBUSY-STATUS] The note also depends on WHY it failed, which can change (absent -> busy) while
        // IsAobMakerAvailable stays false and so raises nothing: ApplyAobMakerProbe repaints it regardless.
        ApplyAobMakerProbe(ok);
    }

    internal const string KeyTrainerPushed = "str.TP.Trainer.Pushed";
    internal const string KeyStealthReleased = "str.TP.StReleased";
    internal const string KeyStealthNothing = "str.TP.StNothingToRelease";
    private static string StealthReleasedText => AobMakerStatus.Say(KeyStealthReleased, "Released the stealth-meter hold.");
    private static string StealthNothingText => AobMakerStatus.Say(KeyStealthNothing,
        "No stealth meter is known to this card, so Reset sent nothing. Detect the meter first, then Reset.");
    internal const string KeyStealthNothingHeld = "str.TP.StNothingHeld";
    internal static string StealthNothingHeldText => AobMakerStatus.Say(KeyStealthNothingHeld,
        "Nothing is held, so Reset sent nothing.");

    internal const string KeyBugItNotCopied = "str.TP.BugItNotCopied";
    /// <summary>Copy as BugItGo fills the Run field whatever the clipboard does, so a refused copy keeps that half of
    /// the line and drops the claim: the clipboard still holds what was there before.</summary>
    internal static string BugItNotCopiedText(string bugItGo)
        => AobMakerStatus.Say(KeyBugItNotCopied,
            "BugIt: {0} (filled the Run field; not copied, so do not paste: the clipboard still holds what was there before).",
            bugItGo);

    internal const string KeyBugItParentRelative = "str.TP.BugItParentRelative";
    /// <summary>[TELEPORT-BUGITGO-PARENTREL] A "BugItGo X Y Z" string claims world coordinates to whatever reads it --
    /// the Run field, the game's own console -- and cannot carry the parent-relative flag a marker keeps, so Copy as
    /// BugItGo refuses such a read instead of handing it on.</summary>
    internal static string BugItParentRelativeText => AobMakerStatus.Say(KeyBugItParentRelative,
        "⚠ BugIt: not copied, and the Run field was emptied. The pose came from a PARENT-RELATIVE read (an attached " +
        "pawn whose world position could not be read), so these numbers are not world coordinates, and BugItGo would " +
        "drive the pawn there as if they were. Copy again while the game is responding (focus it, or turn on Keep " +
        "Foreground), or once off the vehicle or mount.");

    internal const string KeyRecallParentRelative = "str.TP.RecallParentRelative";
    internal const string KeyForceParentRelative = "str.TP.ForceParentRelative";
    /// <summary>[TELEPORT-RECALL-PARENTREL] Recall and Force of a marker saved from a parent-relative read: the DLL
    /// refuses both (-16). Force overrides only the map check; nothing makes relative numbers world coordinates.</summary>
    internal static string RecallParentRelativeText(bool force, int markerNumber) => force
        ? AobMakerStatus.Say(KeyForceParentRelative,
            "⚠ Force {0}: refused — the marker was saved from a PARENT-RELATIVE read (an attached pawn whose world " +
            "position could not be read), so it is not world coordinates, and Force cannot change that. Nothing moved. " +
            "Save it again while the game is responding (focus it, or turn on Keep Foreground), or once off the " +
            "vehicle or mount.", markerNumber)
        : AobMakerStatus.Say(KeyRecallParentRelative,
            "⚠ Recall {0}: refused — the marker was saved from a PARENT-RELATIVE read (an attached pawn whose world " +
            "position could not be read), so it is not world coordinates; Force refuses it too. Nothing moved. Save it " +
            "again while the game is responding (focus it, or turn on Keep Foreground), or once off the vehicle or " +
            "mount.", markerNumber);

    internal const string KeyMarkerSavedParentRelative = "str.TP.MarkerSavedParentRelative";
    /// <summary>[TELEPORT-RECALL-PARENTREL] The producer-side half: the save says Recall and Force will refuse the
    /// marker, so the refusal is not the first the user hears of it.</summary>
    internal static string MarkerSavedParentRelativeText(int markerNumber) => AobMakerStatus.Say(
        KeyMarkerSavedParentRelative,
        "Marker {0} saved — ⚠ from a PARENT-RELATIVE read: these are not world coordinates, so Recall and Force will " +
        "refuse it. Save it again while the game is responding, or once off the vehicle or mount.", markerNumber);

    internal const string KeyRelativeParentRelative = "str.TP.RelParentRelative";
    /// <summary>[TELEPORT-RECALL-PARENTREL] TP facing direction steps from the current pose; a parent-relative one has
    /// no world position to step from, and the DLL refuses (-16).</summary>
    internal static string RelativeParentRelativeText => AobMakerStatus.Say(KeyRelativeParentRelative,
        "⚠ TP facing: refused — the current position came from a PARENT-RELATIVE read (an attached pawn whose world " +
        "position could not be read), so there is no world position to step from. Nothing moved. Try again while the " +
        "game is responding (focus it, or turn on Keep Foreground), or once off the vehicle or mount.");

    internal const string KeyCoordFillParentRelative = "str.TP.CoordFillParentRelative";
    /// <summary>[TELEPORT-RECALL-PARENTREL] Whatever reads the coordinate boxes takes them for world coordinates, and
    /// they cannot carry the flag, so Fill from current pos refuses such a read.</summary>
    internal static string CoordFillParentRelativeText => AobMakerStatus.Say(KeyCoordFillParentRelative,
        "⚠ Not filled: the current pose came from a PARENT-RELATIVE read (an attached pawn whose world position could " +
        "not be read), so these numbers are not world coordinates. Fill again while the game is responding (focus it, " +
        "or turn on Keep Foreground), or once off the vehicle or mount.");

    internal const string KeyLibParentRelative = "str.TP.LibParentRelative";
    /// <summary>[TELEPORT-RECALL-PARENTREL] A library entry has no field for the flag, and its CSV and CE exports claim
    /// world coordinates, so Save current pos and Update from current refuse such a read.</summary>
    internal static string LibParentRelativeText => AobMakerStatus.Say(KeyLibParentRelative,
        "⚠ The library was not changed: the current pose came from a PARENT-RELATIVE read (an attached pawn whose " +
        "world position could not be read), so these numbers are not world coordinates. Try again while the game is " +
        "responding (focus it, or turn on Keep Foreground), or once off the vehicle or mount.");

    internal const string KeyLastEmpty = "str.TP.LastEmpty";
    /// <summary>[TELEPORT-RECALL-PARENTREL] Recall last on an empty slot. A jump whose position could not be read in
    /// world coordinates saves no undo point, so "every jump auto-saves it" is not true.</summary>
    internal static string LastEmptyText => AobMakerStatus.Say(KeyLastEmpty,
        "No last position yet — it is auto-saved just before a jump, unless the position then could not be read in " +
        "world coordinates (a parent-relative read on a vehicle or mount).");

    internal const string KeyLastEmptySummary = "str.TP.LastEmptySummary";
    /// <summary>[TELEPORT-RECALL-PARENTREL] The Last Position row before any undo point is stored.</summary>
    internal static string LastEmptySummaryText => AobMakerStatus.Say(KeyLastEmptySummary,
        "(none yet — auto-saved just before a jump)");

    internal const string KeyCoordNoDllNotAdded = "str.TP.LibNoDllNotAdded";
    /// <summary>[COORDPICK-OVERSIZE-REASON] A no-DLL picker push refused with a reason says it; the reason's own closing
    /// period is dropped, as the sentence adds one.</summary>
    private static string CoordNoDllNotAddedText(string why)
        => AobMakerStatus.Say(KeyCoordNoDllNotAdded, "⚠ The no-DLL picker was not added to Cheat Engine: {0}.",
                              why.TrimEnd('.'));

    internal const string KeyCoordEditNoQuote = "str.TP.LibEditNoQuote";
    /// <summary>[B21-CSV-QUOTE-HOLES] The Label/Group editor's refusal: a field the edit changes may not hold a
    /// double quote, even one it already held -- so the text states that rule, not that a quote was typed.</summary>
    internal static string CoordEditNoQuoteText => AobMakerStatus.Say(KeyCoordEditNoQuote,
        "A label or group you change cannot contain a double quote (\"). Nothing was changed.");

    internal const string KeyCoordNoDllTimedOut = "str.TP.LibNoDllTimedOut";
    /// <summary>[COORDPICK-TIMEDOUT-TEXT] No reply is not "nothing was added": the plugin may have made the record
    /// after the wait gave up (AOBMaker reply section 3 rule 8), and a second press would add a second picker. The
    /// bridge reports a pipe that broke after the request the same way, so the line names both causes.</summary>
    internal static string CoordNoDllTimedOutText => AobMakerStatus.Say(KeyCoordNoDllTimedOut,
        "⚠ No reply from Cheat Engine for the no-DLL picker (it timed out, or the pipe closed): it may still have been added. " +
        "Check Cheat Engine's address list before pressing again.");

    internal const string KeyCoordNoDllNotReached = "str.TP.LibNoDllNotReached";
    /// <summary>[COORDPICK-TIMEDOUT-TEXT] The pipe never opened, so nothing was sent. <paramref name="unavailable"/> is
    /// the bridge's own reason: a pipe another client holds is not a closed Cheat Engine ([W1-PIPEBUSY-STATUS]).</summary>
    internal static string CoordNoDllNotReachedText(string unavailable) => AobMakerStatus.Say(KeyCoordNoDllNotReached,
        "⚠ {0}; nothing was added.", unavailable);

    internal const string KeyCoordNoDllRefusedNoReason = "str.TP.LibNoDllRefusedNoReason";
    /// <summary>[COORDPICK-TIMEDOUT-TEXT] A reply came back, not created and with no reason: the plugin was reached, so
    /// the line says it refused.</summary>
    internal static string CoordNoDllRefusedNoReasonText => AobMakerStatus.Say(KeyCoordNoDllRefusedNoReason,
        "⚠ Cheat Engine refused the no-DLL picker without a reason; nothing was added.");

    /// <summary>[AOBM-TRAINER-SETUP-MODAL] The trainer arrives unticked, so the success line has to say what to tick.</summary>
    internal static string TrainerPushedText(int entries)
        => AobMakerStatus.Say(KeyTrainerPushed,
            "Standalone trainer pushed to CE ({0} entries): tick Setup first, then the features you want. No DLL needed henceforth.",
            entries);

    // [TRAINER-PUSH-TIMEDOUT-TEXT] Why the push stopped at an entry, split as the no-DLL picker's is
    // ([COORDPICK-TIMEDOUT-TEXT]): a lost reply may have made the entry, the others made nothing. {0} entries were
    // pushed of {1}; {2} names the entry the push stopped at.
    internal const string KeyTrainerTimedOut = "str.TP.Trainer.TimedOut";
    internal const string KeyTrainerNotAdded = "str.TP.Trainer.NotAdded";
    internal const string KeyTrainerNotReached = "str.TP.Trainer.NotReached";
    internal const string KeyTrainerRefusedNoReason = "str.TP.Trainer.RefusedNoReason";
    internal static string TrainerTimedOutText(int ok, int total, string entry)
        => AobMakerStatus.Say(KeyTrainerTimedOut,
            "⚠ Pushed {0}/{1} entries — no reply from Cheat Engine for '{2}' (it timed out, or the pipe closed): it may " +
            "still have been added. Check Cheat Engine's address list before pushing again.", ok, total, entry);
    internal static string TrainerNotAddedText(int ok, int total, string entry, string why)
        => AobMakerStatus.Say(KeyTrainerNotAdded, "⚠ Pushed {0}/{1} entries — '{2}' was not added: {3}.",
            ok, total, entry, why.TrimEnd('.'));
    internal static string TrainerNotReachedText(int ok, int total, string entry, string unavailable)
        => AobMakerStatus.Say(KeyTrainerNotReached, "⚠ Pushed {0}/{1} entries — {3}; '{2}' and the rest were not added.",
            ok, total, entry, unavailable);
    internal static string TrainerRefusedNoReasonText(int ok, int total, string entry)
        => AobMakerStatus.Say(KeyTrainerRefusedNoReason,
            "⚠ Pushed {0}/{1} entries — Cheat Engine refused '{2}' without a reason; it and the rest were not added.",
            ok, total, entry);

    /// <summary>
    /// Fetch baked offsets from the DLL, emit a no-DLL standalone CE-Lua trainer
    /// (Move Speed / Gravity / Super Jump / GodMode / coordinate TP), and push each
    /// entry into CE via AOBMaker, every one unticked. Gated on AOBMaker — no
    /// clipboard/disk fallback by design (see project-standalone-ce-lua-trainer).
    /// </summary>
    [RelayCommand]
    private async Task ExportTrainerAsync()
    {
        if (_aobMaker == null || !_aobMaker.IsAvailable)
        {
            StatusText = "AOBMaker plugin not detected — cannot push the trainer into CE.";
            return;
        }
        if (_engineState == null || string.IsNullOrWhiteSpace(_engineState.GWorldAob))
        {
            StatusText = "GWorld AOB unavailable — connect and scan first.";
            return;
        }

        IsBusy = true;
        try
        {
            StatusText = "Fetching baked offsets…";
            var offs = await _dump.GetTrainerOffsetsAsync();
            offs.Module = _engineState.ModuleName;
            offs.GWorldAob = _engineState.GWorldAob;
            offs.GWorldAobPos = _engineState.GWorldAobPos;
            offs.GWorldAobLen = _engineState.GWorldAobLen;

            if (!offs.IsUsable)
            {
                StatusText = offs.Code != 0
                    ? $"Trainer offsets unavailable (code {offs.Code}). Enter gameplay so a pawn is live, then retry."
                    : "Trainer offsets incomplete (pawn / RootComponent not resolved).";
                return;
            }

            var entries = StandaloneTrainerScriptGenerator.Generate(offs);
            int ok = 0;
            string? stopped = null;   // why the push stopped short, null when every entry went in
            foreach (var e in entries)
            {
                // [AOBM-TRAINER-SETUP-MODAL] Unticked, Setup included. A Setup that fails calls showMessage, the house
                // style for refusals. Activated by the push, the plugin runs it on CE's main thread while its single
                // bridge worker waits, so that modal blocks every bridge client until the user closes it, and an
                // immediate read-back still sees Active=true. Ticked by the user in CE, no bridge call waits on the
                // activation, and the bridge keeps serving other clients while that modal is open -- only the worker
                // that is itself waiting on the activation stalls.
                var pushed = await _aobMaker.CreateAAScriptDetailedAsync(e.Description, e.Script, autoActivate: false,
                                                                         group: CeGroupTrainer);
                if (pushed.Created) { ok++; continue; }
                stopped = pushed.TimedOut
                    ? TrainerTimedOutText(ok, entries.Count, e.Description)
                    : pushed.Message is { } why
                        ? TrainerNotAddedText(ok, entries.Count, e.Description, why)
                    : _aobMaker.IsAvailable   // a reply arrived; only a connect that failed leaves the bridge unavailable
                        ? TrainerRefusedNoReasonText(ok, entries.Count, e.Description)
                        : TrainerNotReachedText(ok, entries.Count, e.Description, AobMakerUnavailable.Text(_aobMaker));
                break;
            }
            ApplyAobMakerProbe(_aobMaker.IsAvailable);
            StatusText = stopped ?? TrainerPushedText(ok);
            _log.Info($"Standalone trainer export: {ok}/{entries.Count} entries pushed to CE");
        }
        catch (Exception ex)
        {
            StatusText = $"Trainer export failed: {ex.Message}";
            _log.Error("Standalone trainer export failed", ex);
        }
        finally { IsBusy = false; }
    }

    // ── Current pose ───────────────────────────────────────────────────
    [ObservableProperty] private string _poseX = "—";
    [ObservableProperty] private string _poseY = "—";
    [ObservableProperty] private string _poseZ = "—";
    [ObservableProperty] private string _posePitch = "—";
    [ObservableProperty] private string _poseYaw = "—";
    [ObservableProperty] private string _poseRoll = "—";
    [ObservableProperty] private string _poseMap = "";
    [ObservableProperty] private string _poseSource = "";

    /// <summary>The pose on the card is PARENT-RELATIVE, not world coordinates: an attached pawn whose
    /// world-space read failed. A state the card shows, not a status line a later message erases.
    /// [W2-POSEATTACH-QUIETPOLL]</summary>
    [ObservableProperty] private bool _poseParentRelative;

    /// <summary>Resolved pawn address shown on the Current Pose card ("" when
    /// unavailable) — this is the object the "Locate in GWorld" button targets.</summary>
    [ObservableProperty] private string _pawnAddrDisplay = "";

    // ── Live velocity / acceleration (from the pawn's CharacterMovement) ───
    // Polled in the same round-trip as the pose (Feature A). Values are cm/s
    // (velocity) / cm/s² (acceleration). On pawns with no CharacterMovement
    // (vehicle / custom movement framework) the readouts show "—" and
    // MovementNote explains why, rather than a misleading 0.
    [ObservableProperty] private string _velX = "—";
    [ObservableProperty] private string _velY = "—";
    [ObservableProperty] private string _velZ = "—";
    [ObservableProperty] private string _speed = "—";
    [ObservableProperty] private string _accX = "—";
    [ObservableProperty] private string _accY = "—";
    [ObservableProperty] private string _accZ = "—";
    /// <summary>Non-empty when velocity/acceleration are unavailable (no
    /// CharacterMovement) — shown as a small hint under the readout.</summary>
    [ObservableProperty] private string _movementNote = "";

    [ObservableProperty] private bool _autoRefresh;

    // ── Camera POV (read-only) ─────────────────────────────────────────
    // The on-screen camera (APlayerCameraManager), DISTINCT from the pawn pose
    // above. There is no Set POV — the view is recomputed every tick (see
    // TeleportPov / teleport-spec). Manual Get only (not part of the auto-poll,
    // which reads the cheap raw pawn pose; POV needs a game-thread invoke).
    [ObservableProperty] private string _povX = "—";
    [ObservableProperty] private string _povY = "—";
    [ObservableProperty] private string _povZ = "—";
    [ObservableProperty] private string _povPitch = "—";
    [ObservableProperty] private string _povYaw = "—";
    [ObservableProperty] private string _povRoll = "—";
    [ObservableProperty] private string _povFov = "—";
    /// <summary>"invoke" / "raw" — how the POV was read ("raw" = cached-POV
    /// fallback, shown as a chip so the user knows the getters didn't respond).</summary>
    [ObservableProperty] private string _povSource = "";
    /// <summary>"Δ to pawn: 412.3 uu …" — the camera↔pawn distance plus the hint
    /// that an independent camera barely moves it after a teleport.</summary>
    [ObservableProperty] private string _povDelta = "";

    // ── Cursor teleport ────────────────────────────────────────────────
    [ObservableProperty] private double _zOffset = 100.0;

    // ── NumericUpDown façades ────────────────────────────────────────────────
    // [SNAPINTERVAL-2026-08-20] NumericUpDown.Value is decimal? (measured: Avalonia 12.1.1), and
    // clearing the text box drives it to null with no way to opt out at the control. Bound straight
    // at the non-nullable properties above, a COMPILED binding — which this app uses everywhere —
    // cannot convert that and paints a raw
    //   System.InvalidCastException: Could not convert '(null)' (null) to System.Int32
    // in a validation line under the control, leaving the field blank while the old value is still
    // the one in force. Binding a decimal? instead means no conversion is attempted.
    //
    // ⚠ These only absorb the empty box; they do not clamp. Range belongs to whoever already states
    // it (the control's Minimum/Maximum, or a view-model guard such as OnAutoRefreshIntervalSecChanged),
    // and several of these inputs have no meaningful range at all. See Helpers/NumericInput.cs.

    /// <inheritdoc cref="ZOffset"/>
    public decimal? ZOffsetValue
    {
        get => NumericInput.ToControlValue(ZOffset);
        set
        {
            ZOffset = NumericInput.KeepCurrentIfEmpty(value, ZOffset);
            // Notify UNCONDITIONALLY. A rejected or emptied entry leaves the backing value
            // unchanged, so nothing else would raise a change and the control would keep
            // painting an empty box while a different value was in force. [SNAPINTERVAL-2026-08-20]
            OnPropertyChanged();
        }
    }

    partial void OnZOffsetChanged(double value) => OnPropertyChanged(nameof(ZOffsetValue));

    /// <inheritdoc cref="TraceChannel"/>
    public decimal? TraceChannelValue
    {
        get => (decimal)TraceChannel;
        set
        {
            TraceChannel = NumericInput.KeepCurrentIfEmpty(value, TraceChannel);
            // Notify UNCONDITIONALLY. A rejected or emptied entry leaves the backing value
            // unchanged, so nothing else would raise a change and the control would keep
            // painting an empty box while a different value was in force. [SNAPINTERVAL-2026-08-20]
            OnPropertyChanged();
        }
    }

    partial void OnTraceChannelChanged(int value) => OnPropertyChanged(nameof(TraceChannelValue));

    /// <inheritdoc cref="RelativeDistance"/>
    public decimal? RelativeDistanceValue
    {
        get => NumericInput.ToControlValue(RelativeDistance);
        set
        {
            RelativeDistance = NumericInput.KeepCurrentIfEmpty(value, RelativeDistance);
            // Notify UNCONDITIONALLY. A rejected or emptied entry leaves the backing value
            // unchanged, so nothing else would raise a change and the control would keep
            // painting an empty box while a different value was in force. [SNAPINTERVAL-2026-08-20]
            OnPropertyChanged();
        }
    }

    partial void OnRelativeDistanceChanged(double value) => OnPropertyChanged(nameof(RelativeDistanceValue));

    /// <inheritdoc cref="CoordX"/>
    public decimal? CoordXValue
    {
        get => NumericInput.ToControlValue(CoordX);
        set
        {
            CoordX = NumericInput.KeepCurrentIfEmpty(value, CoordX);
            // Notify UNCONDITIONALLY. A rejected or emptied entry leaves the backing value
            // unchanged, so nothing else would raise a change and the control would keep
            // painting an empty box while a different value was in force. [SNAPINTERVAL-2026-08-20]
            OnPropertyChanged();
        }
    }

    partial void OnCoordXChanged(double value) => OnPropertyChanged(nameof(CoordXValue));

    /// <inheritdoc cref="CoordY"/>
    public decimal? CoordYValue
    {
        get => NumericInput.ToControlValue(CoordY);
        set
        {
            CoordY = NumericInput.KeepCurrentIfEmpty(value, CoordY);
            // Notify UNCONDITIONALLY. A rejected or emptied entry leaves the backing value
            // unchanged, so nothing else would raise a change and the control would keep
            // painting an empty box while a different value was in force. [SNAPINTERVAL-2026-08-20]
            OnPropertyChanged();
        }
    }

    partial void OnCoordYChanged(double value) => OnPropertyChanged(nameof(CoordYValue));

    /// <inheritdoc cref="CoordZ"/>
    public decimal? CoordZValue
    {
        get => NumericInput.ToControlValue(CoordZ);
        set
        {
            CoordZ = NumericInput.KeepCurrentIfEmpty(value, CoordZ);
            // Notify UNCONDITIONALLY. A rejected or emptied entry leaves the backing value
            // unchanged, so nothing else would raise a change and the control would keep
            // painting an empty box while a different value was in force. [SNAPINTERVAL-2026-08-20]
            OnPropertyChanged();
        }
    }

    partial void OnCoordZChanged(double value) => OnPropertyChanged(nameof(CoordZValue));

    /// <inheritdoc cref="CoordPitch"/>
    public decimal? CoordPitchValue
    {
        get => NumericInput.ToControlValue(CoordPitch);
        set
        {
            CoordPitch = NumericInput.KeepCurrentIfEmpty(value, CoordPitch);
            // Notify UNCONDITIONALLY. A rejected or emptied entry leaves the backing value
            // unchanged, so nothing else would raise a change and the control would keep
            // painting an empty box while a different value was in force. [SNAPINTERVAL-2026-08-20]
            OnPropertyChanged();
        }
    }

    partial void OnCoordPitchChanged(double value) => OnPropertyChanged(nameof(CoordPitchValue));

    /// <inheritdoc cref="CoordYaw"/>
    public decimal? CoordYawValue
    {
        get => NumericInput.ToControlValue(CoordYaw);
        set
        {
            CoordYaw = NumericInput.KeepCurrentIfEmpty(value, CoordYaw);
            // Notify UNCONDITIONALLY. A rejected or emptied entry leaves the backing value
            // unchanged, so nothing else would raise a change and the control would keep
            // painting an empty box while a different value was in force. [SNAPINTERVAL-2026-08-20]
            OnPropertyChanged();
        }
    }

    partial void OnCoordYawChanged(double value) => OnPropertyChanged(nameof(CoordYawValue));

    /// <inheritdoc cref="CoordRoll"/>
    public decimal? CoordRollValue
    {
        get => NumericInput.ToControlValue(CoordRoll);
        set
        {
            CoordRoll = NumericInput.KeepCurrentIfEmpty(value, CoordRoll);
            // Notify UNCONDITIONALLY. A rejected or emptied entry leaves the backing value
            // unchanged, so nothing else would raise a change and the control would keep
            // painting an empty box while a different value was in force. [SNAPINTERVAL-2026-08-20]
            OnPropertyChanged();
        }
    }

    partial void OnCoordRollChanged(double value) => OnPropertyChanged(nameof(CoordRollValue));

    /// <inheritdoc cref="CoordZTolerance"/>
    public decimal? CoordZToleranceValue
    {
        get => NumericInput.ToControlValue(CoordZTolerance);
        set
        {
            CoordZTolerance = NumericInput.KeepCurrentIfEmpty(value, CoordZTolerance);
            // Notify UNCONDITIONALLY. A rejected or emptied entry leaves the backing value
            // unchanged, so nothing else would raise a change and the control would keep
            // painting an empty box while a different value was in force. [SNAPINTERVAL-2026-08-20]
            OnPropertyChanged();
        }
    }

    /// <inheritdoc cref="SeeThroughPierce"/>
    public decimal? SeeThroughPierceValue
    {
        get => (decimal)SeeThroughPierce;
        set
        {
            SeeThroughPierce = NumericInput.KeepCurrentIfEmpty(value, SeeThroughPierce);
            // Notify UNCONDITIONALLY. A rejected or emptied entry leaves the backing value
            // unchanged, so nothing else would raise a change and the control would keep
            // painting an empty box while a different value was in force. [SNAPINTERVAL-2026-08-20]
            OnPropertyChanged();
        }
    }

    [ObservableProperty] private int _traceChannel;      // ETraceTypeQuery byte
    [ObservableProperty] private bool _fallbackToCenter = true;

    /// <summary>Global cursor-teleport hotkey toggle. When on, the dumper grabs
    /// the first free combo (Ctrl+F8→F5, then Alt+F8→F5) so the user can keep
    /// the game focused (cursor in the game) and fire a cursor teleport.</summary>
    [ObservableProperty] private bool _cursorHotkeyEnabled;
    [ObservableProperty] private string _cursorHotkeyLabel = "";

    // ── BugItGo interop ────────────────────────────────────────────────
    [ObservableProperty] private string _bugItGoInput = "";

    // ── Debug Camera (Genau/Wirbel via set_debug_camera) ───────────────
    /// <summary>Tri-state badge text: "ON" / "OFF" / "Unknown". The deterministic
    /// enable/disable + the "return the camera back" handling all live DLL-side;
    /// this VM is a thin client over set_debug_camera / get_debug_camera_state,
    /// the same path the Console panel uses.</summary>
    [ObservableProperty] private string _debugCameraState = "Unknown";
    [ObservableProperty] private string _debugCameraBadgeColor = "#888888";

    // ── God Mode (Solitar via set_god_mode) ────────────────────────────
    /// <summary>Tri-state badge: "ON" (immune) / "OFF" / "Unknown". The pawn
    /// resolution, bitfield write, and re-assert worker all live DLL-side; this
    /// VM is a thin client over set_god_mode / get_god_mode.</summary>
    [ObservableProperty] private string _godModeState = "Unknown";
    [ObservableProperty] private string _godModeBadgeColor = "#888888";

    // ── Foreground lock (Grausam via set_foreground_lock) ──────────────
    /// <summary>Badge: "ON" / "OFF" / "Unknown". When ON, the DLL hooks
    /// GetForegroundWindow so the game never idles/pauses on focus loss — needed
    /// for invoke/POV ops on games like Persona 3 Reload that halt the game thread
    /// when backgrounded (t.IdleWhenNotForeground).</summary>
    [ObservableProperty] private string _foregroundLockState = "Unknown";
    [ObservableProperty] private string _foregroundLockBadgeColor = "#888888";

    // ── Move Speed multiplier (Laufen via set_movement_multiplier) ─────
    /// <summary>Tri-state badge: "ON" (held) / "OFF" / "Unavailable". The pawn →
    /// CharacterMovement resolution, MaxWalkSpeed write, base-value cache and
    /// re-assert worker all live DLL-side; this VM is a thin client over
    /// get_movement_params / set_movement_multiplier / reset_movement.</summary>
    [ObservableProperty] private string _moveSpeedState = "Unknown";
    [ObservableProperty] private string _moveSpeedBadgeColor = "#888888";

    /// <summary>Log-scale slider position: the multiplier is 10^exponent, so
    /// exponent ∈ [-1, 1] maps to 10%…1000% with 100% (1.0×) at the centre. A
    /// log scale gives equal slider travel to halving and doubling.</summary>
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(MoveSpeedPercentText))]
    private double _moveSpeedExponent;

    /// <summary>Live "Current: 600 (base 600)" readout for the current pawn.</summary>
    [ObservableProperty] private string _moveSpeedCurrentText = "—";

    /// <summary>Multiplier the slider currently represents (10^exponent).</summary>
    public double MoveSpeedMultiplier => Math.Pow(10.0, MoveSpeedExponent);

    /// <summary>Slider position as a percentage string (e.g. "250%").</summary>
    public string MoveSpeedPercentText => $"{Math.Round(MoveSpeedMultiplier * 100.0)}%";

    // ── Time dilation (Hemmung via set_time_dilation) ──────────────────
    // Two INDEPENDENT levers, held simultaneously by the DLL re-assert worker:
    // whole-world AWorldSettings::TimeDilation and per-pawn
    // AActor::CustomTimeDilation. The effective pawn rate is world × pawn, so
    // World 0.5× + Player 2× = the player at normal speed in a half-speed world
    // (bullet time). Each lever has its own slider / badge / readout / commands.

    /// <summary>Absolute WORLD dilation (AWorldSettings::TimeDilation): 1.0 =
    /// normal, 0.5 = half, 0 = frozen, 3 = triple. Linear slider (0…3).</summary>
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(WorldTimePercentText))]
    [NotifyPropertyChangedFor(nameof(PawnEffectiveRateText))]
    private double _worldTimeDilation = 1.0;

    /// <summary>Absolute PLAYER dilation (AActor::CustomTimeDilation), same scale.</summary>
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(PawnTimePercentText))]
    [NotifyPropertyChangedFor(nameof(PawnEffectiveRateText))]
    private double _pawnTimeDilation = 1.0;

    /// <summary>Tri-state badge for the world lever: "ON" / "OFF" / "Unavailable".</summary>
    [ObservableProperty] private string _worldTimeState = "Unknown";
    [ObservableProperty] private string _worldTimeBadgeColor = "#888888";

    /// <summary>Tri-state badge for the player lever.</summary>
    [ObservableProperty] private string _pawnTimeState = "Unknown";
    [ObservableProperty] private string _pawnTimeBadgeColor = "#888888";

    /// <summary>Live "Current: 0.5× (held; natural 1×)" readout per lever.</summary>
    [ObservableProperty] private string _worldTimeCurrentText = "—";
    [ObservableProperty] private string _pawnTimeCurrentText = "—";

    /// <summary>Slider position as a percentage string (e.g. "50%").</summary>
    public string WorldTimePercentText => $"{Math.Round(WorldTimeDilation * 100.0)}%";
    public string PawnTimePercentText => $"{Math.Round(PawnTimeDilation * 100.0)}%";

    /// <summary>Player's effective time rate = world × pawn — UE multiplies the
    /// global AWorldSettings.TimeDilation into the pawn's CustomTimeDilation, so
    /// "Whole world" inherently slows the player too. Surfacing the product makes
    /// that visible (and shows the bullet-time combo: World 0.5× + Player 2× = the
    /// player at 1× in a half-speed world). Reactive to both sliders.</summary>
    public string PawnEffectiveRateText => string.Format(CultureInfo.InvariantCulture,
        "Combined player speed: {0:0.###}×  (world {1:0.###} * pawn {2:0.###})",
        WorldTimeDilation * PawnTimeDilation, WorldTimeDilation, PawnTimeDilation);

    /// <summary>The two dilation levers, for the shared apply/reset/readout core.</summary>
    private enum TimeLane { World, Pawn }
    private static string LaneKey(TimeLane lane) => lane == TimeLane.Pawn ? "pawn" : "global";
    private static string LaneName(TimeLane lane) => lane == TimeLane.Pawn ? "Player" : "World";

    // ── Gravity multiplier (Laufen via "gravity" knob = GravityScale) ──
    /// <summary>Tri-state badge: "ON" (held) / "OFF" / "Unavailable".</summary>
    [ObservableProperty] private string _gravityState = "Unknown";
    [ObservableProperty] private string _gravityBadgeColor = "#888888";

    /// <summary>Log-scale slider: multiplier = 10^exponent, exponent ∈ [-1,1] ⇒
    /// 10%…1000% of GravityScale with 100% (1.0×) at centre. &lt;100% = floaty /
    /// moon-jump, &gt;100% = heavy.</summary>
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(GravityPercentText))]
    private double _gravityExponent;

    [ObservableProperty] private string _gravityCurrentText = "—";

    public double GravityMultiplier => Math.Pow(10.0, GravityExponent);
    public string GravityPercentText => $"{Math.Round(GravityMultiplier * 100.0)}%";

    // ── Super Jump (Laufen via "jump" knob = JumpZVelocity) ────────────
    /// <summary>Tri-state badge: "ON" (high-jump held) / "OFF" / "Unavailable".
    /// Persistent toggle (Force ON keeps re-asserting), mirroring God Mode.</summary>
    [ObservableProperty] private string _superJumpState = "Unknown";
    [ObservableProperty] private string _superJumpBadgeColor = "#888888";

    /// <summary>Log-scale slider for jump HEIGHT (10%…3000%, 100% = base). Apex
    /// height h ∝ JumpZVelocity², so the applied velocity multiplier is
    /// √(heightMultiplier) — see <see cref="SuperJumpVelocityMultiplier"/>.</summary>
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(SuperJumpPercentText))]
    private double _superJumpExponent;

    [ObservableProperty] private string _superJumpCurrentText = "—";

    /// <summary>Tracks whether the high-jump override is currently held (so the
    /// global hotkey can toggle it).</summary>
    private bool _superJumpActive;

    /// <summary>Desired jump-HEIGHT multiplier the slider represents.</summary>
    public double SuperJumpHeightMultiplier => Math.Pow(10.0, SuperJumpExponent);

    /// <summary>The JumpZVelocity multiplier to actually apply: √(heightMult),
    /// since apex height scales with the square of launch velocity.</summary>
    public double SuperJumpVelocityMultiplier => Math.Sqrt(SuperJumpHeightMultiplier);

    /// <summary>Slider position as a jump-height percentage (e.g. "400%").</summary>
    public string SuperJumpPercentText => $"{Math.Round(SuperJumpHeightMultiplier * 100.0)}%";

    // ── Fly (Dunste — no-gravity keyboard-driven 3D flight) ────────────
    /// <summary>Tri-state badge: "ON" (flying) / "OFF" / "Unavailable" (no CMC).</summary>
    [ObservableProperty] private string _flyState = "Unknown";
    [ObservableProperty] private string _flyBadgeColor = "#888888";

    /// <summary>Flight speed in uu/s (50…20000). Pushed to the DLL live while fly
    /// is active; otherwise applied on the next enable.</summary>
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(FlySpeedText))]
    private double _flySpeed = 1200.0;

    /// <summary>Active keyboard preset (index = DLL preset id): 0 = WASD,
    /// 1 = numpad, 2 = arrows. Turn is view-relative (the mouse).</summary>
    [ObservableProperty] private int _flyPresetIndex;

    /// <summary>Noclip: the same velocity-drive with the actor's collision off, so the
    /// flight passes through walls (Dunste.h); off = collision kept.</summary>
    [ObservableProperty] private bool _flyNoclip;

    [ObservableProperty] private string _flyCurrentText = "—";

    /// <summary>Whether the DLL's Fly worker runs, as its last reply said -- also behind an Unavailable badge, since
    /// with no pawn the worker waits and flies the next one: whether a flight is there to turn off is decided by this,
    /// not by the badge. [EXPOFF-ROUND3-PAUSED]</summary>
    private bool _flyActive;
    /// <summary>[EXPOFF-ROUND3-PAUSED] The last Fly reading was a reply, not a failure or a disconnect: only then does
    /// <see cref="_flyActive"/> say whether the worker runs, so a teardown that left Fly alone may pay its debt.</summary>
    private bool _flyKnown;

    /// <summary>Slider readout, e.g. "1200 uu/s".</summary>
    public string FlySpeedText => $"{Math.Round(FlySpeed)} uu/s";

    /// <summary>Preset labels for the dropdown (index = DLL preset id — the order
    /// MUST match Dunste::Preset). Turn is the mouse (view-relative).</summary>
    public System.Collections.Generic.IReadOnlyList<string> FlyPresets { get; } = new[]
    {
        "WASD move  ·  Z/C up-down",
        "Numpad 8/4/2/6 move  ·  1/3 up-down",
        "Arrows move  ·  PgUp/PgDn up-down",
    };

    // ── See-through occluders (Schlacht) ───────────────────────────────
    /// <summary>Tri-state badge: "ON" / "OFF" / "Unavailable".</summary>
    [ObservableProperty] private string _seeThroughState = "Unknown";
    [ObservableProperty] private string _seeThroughBadgeColor = "#888888";
    [ObservableProperty] private string _seeThroughCurrentText = "—";

    /// <summary>Pierce depth: how many nearest occluders to hide along the view ray
    /// (1 = just the nearest object, e.g. a painting; 2 = it + the wall behind, …).
    /// Pawns/Characters on the ray are skipped and don't count.</summary>
    [ObservableProperty] private int _seeThroughPierce = 1;

    /// <summary>Tracks whether see-through is engaged (for the toggle hotkey/button).</summary>
    private bool _seeThroughActive;
    /// <summary>[EXPOFF-ROUND3-PAUSED] The last See-through reading was a reply: see <see cref="_flyKnown"/>.</summary>
    private bool _seeThroughKnown;

    // ── Gravity Direction (Laufen, UE5.3+ GravityDirection vector) ─────
    /// <summary>Tri-state badge: "ON" / "OFF" / "Unavailable" (pre-5.3 / no
    /// reflected GravityDirection).</summary>
    [ObservableProperty] private string _gravDirState = "Unknown";
    [ObservableProperty] private string _gravDirBadgeColor = "#888888";

    /// <summary>Direction components, each a LINEAR slider in [-1, +1] (= -100%…
    /// +100%). The DLL normalizes; default (0,0,-1) = straight down.</summary>
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(GravDirXPercentText))]
    private double _gravDirX;

    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(GravDirYPercentText))]
    private double _gravDirY;

    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(GravDirZPercentText))]
    private double _gravDirZ = -1;

    [ObservableProperty] private string _gravDirCurrentText = "—";

    /// <summary>Tracks whether the gravity-direction override is held (hotkey toggle).</summary>
    private bool _gravDirActive;

    public string GravDirXPercentText => $"{Math.Round(GravDirX * 100.0)}%";
    public string GravDirYPercentText => $"{Math.Round(GravDirY * 100.0)}%";
    public string GravDirZPercentText => $"{Math.Round(GravDirZ * 100.0)}%";

    // ── Directional teleport (move along the pawn's facing) ────────────
    /// <summary>Distance in unreal units to step along the facing direction
    /// (negative = backward).</summary>
    [ObservableProperty] private double _relativeDistance = 100.0;
    /// <summary>True = move on the ground plane (Yaw only, keep Z); false = full
    /// 3D forward of the pawn actor, its pitch included.</summary>
    [ObservableProperty] private bool _relativeHorizontal = true;

    // ── Teleport to explicit coordinates (force, no map check) ─────────
    [ObservableProperty] private double _coordX;
    [ObservableProperty] private double _coordY;
    [ObservableProperty] private double _coordZ;
    /// <summary>Also restore Pitch/Yaw/Roll when teleporting to the coordinates.</summary>
    [ObservableProperty] private bool _coordSetRotation;
    [ObservableProperty] private double _coordPitch;
    [ObservableProperty] private double _coordYaw;
    [ObservableProperty] private double _coordRoll;

    // ── Force mouse cursor (writes APlayerController.bShowMouseCursor) ──
    /// <summary>Tri-state badge: "ON" / "OFF" / "Unknown". One-shot write; games
    /// that re-set the flag every tick may revert it.</summary>
    [ObservableProperty] private string _mouseCursorState = "Unknown";
    [ObservableProperty] private string _mouseCursorBadgeColor = "#888888";

    // ── Startup hotkey-conflict warning ────────────────────────────────
    /// <summary>Non-empty when one or more saved hotkeys could not be re-bound at
    /// startup because another app holds the combo. Shown as a top banner; the
    /// conflicting rows are flagged individually. Kept separate from StatusText so
    /// a connect/disconnect message can't overwrite it.</summary>
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(HasHotkeyWarning))]
    private string _hotkeyWarning = "";

    public bool HasHotkeyWarning => !string.IsNullOrEmpty(HotkeyWarning);

    // ── System "last" position (auto-saved before a jump) ──────────
    /// <summary>True once the DLL has auto-saved a pre-teleport pose (enables
    /// the Recall-last button). System-managed — the user never saves this.</summary>
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(CanRecallLast))]
    private bool _lastValid;

    /// <summary>Human summary of the last auto-saved pose, e.g. "(12.0, 3.0,
    /// 80.0)  World1", or a placeholder until an undo point is stored (a jump whose
    /// position was not world coordinates stores none).</summary>
    [ObservableProperty] private string _lastSummary = LastEmptySummaryText;

    /// <summary>Recall-last is live only when connected, idle, and a pose has
    /// actually been auto-saved.</summary>
    public bool CanRecallLast => CanOperate && LastValid;

    public ObservableCollection<TeleportMarkerRow> Markers { get; } = new();

    /// <summary>Called by MainWindowViewModel on connect/disconnect. On connect,
    /// the marker list is refreshed (markers live in the DLL — they survive a UI
    /// restart as long as the game process lives).</summary>
    public void SetConnected(bool connected)
    {
        IsConnected = connected;
        if (connected)
        {
            StatusText = "Connected";
            RetryRefusedHotkeys();
            _ = RefreshMarkersAsync();
            // Reflect whatever the DLL is ALREADY holding — a dilation, a god-mode
            // `want`, a Fly or Move Speed hold from a previous UI session or a CE
            // record. All of it survives a UI reconnect until the DLL shuts down, so
            // the badges must show it without the user pressing ↻ on each card.
            //
            // ⚠ The prime must cover every badge the disconnect branch below resets, or
            // those cards read "Unknown" over state the DLL could answer for. [BADGEPRIME];
            // tools/check_badge_prime_symmetry.py holds the symmetry.
            //
            // Deliberately NOT the button-driven RefreshXxxAsync methods: those set
            // IsBusy, which flickers every CanOperate-bound button, and write
            // StatusText, which would overwrite the "Connected" just set above.
            ConnectPrime = PrimeHeldBadgesAsync();
            // [EXPOFF-TEARDOWN] An untick still owed -- made while disconnected, or its teardown cut short, unable to
            // read what ran, or refused an OFF -- is paid after the prime: what it finds running of theirs is turned off. Nothing owed, nothing is touched, as a CE
            // record may be running it. A host with no gate has no opt-in to have turned off.
            int gen = ++_connectTeardownGen;
            if (_experimentalGate is { IsEnabled: false, TeardownOwed: true })
                ExperimentalTeardown = TearDownAfterConnectPrimeAsync(ConnectPrime, gen);
            // [MCP-WRITE-GRANTS-2026-11-14] Who else holds each card's feature, once the engine state has said the DLL
            // answers get_holds (it may have come first).
            _ = ReloadAiWriteBlockAsync();
            if (_holdsSupported) StartHoldsPoll();
        }
        else
        {
            StatusText = "Not connected";
            AutoRefresh = false;
            EndHoldsPoll();
            ApplyDebugCameraState(-1);   // badge back to Unknown
            ApplyGodModeState(-1);       // godmode badge back to Unknown
            ApplyForegroundLockState(-1);// foreground-lock badge back to Unknown
            ApplyMoveSpeedState(-1);     // move-speed badge back to Unknown
            MoveSpeedCurrentText = "—";
            ApplyLaneState(TimeLane.World, -1);  // time-dilation badges back to Unknown
            ApplyLaneState(TimeLane.Pawn, -1);
            WorldTimeCurrentText = "—";
            PawnTimeCurrentText = "—";
            ApplyGravityState(-1);       // gravity badge back to Unknown
            GravityCurrentText = "—";
            ApplySuperJumpState(-1);     // super-jump badge back to Unknown
            SuperJumpCurrentText = "—";
            _superJumpActive = false;
            ApplyFlyState(-1);           // fly badge back to Unknown
            FlyCurrentText = "—";
            _flyActive = false;
            ApplySeeThroughState(-1);    // see-through badge back to Unknown
            SeeThroughCurrentText = "—";
            _seeThroughActive = false;
            ApplyGravDirState(-1);       // gravity-direction badge back to Unknown
            GravDirCurrentText = "—";
            _gravDirActive = false;
            ApplyMouseCursorState(-1);   // cursor badge back to Unknown
            ClearPovDisplay();
            // The POSE must go too, and this is the half with a user-visible cost.
            // PoseMap would otherwise survive the disconnect and feed the "current map
            // only" coord filter, so connecting to a DIFFERENT game would load its
            // library and then drop every row against the previous game's map name,
            // self-healing only after a manual Refresh pose.
            ClearPoseDisplay();
            ApplyCoordFilter();
            _pushedQuerySymbols.Clear();   // new game, new CE table
            // Reset the Stealth card too — otherwise a reconnect (possibly to a DIFFERENT
            // game) shows the old game's hold and Hold @0 would send its stale
            // class::field.
            _stealthCandidate = null;
            _stealthArmed = false;   // the hold outlives the pipe; the connect prime claims it again if it can
            _stealthKnown = false;
            _stealthNoneHeld = false;
            StealthFieldText = "—";
            ApplyStealthState(-1);   // [A4-STEALTH-PRIME] Unknown until the connect prime reads the DLL's holds
        }
    }

    partial void OnCursorHotkeyEnabledChanged(bool value)
    {
        if (value)
        {
            if (_globalHotkeys == null) { CursorHotkeyEnabled = false; return; }
            _cursorHotkey?.Dispose();
            _cursorHotkey = _globalHotkeys.RegisterCursorHotkey(OnCursorHotkeyPressed);
            if (_cursorHotkey == null)
            {
                CursorHotkeyLabel = "";
                CursorHotkeyEnabled = false;
                StatusText = "Could not bind a cursor hotkey — Ctrl/Alt+F5..F8 are all taken.";
            }
            else
            {
                CursorHotkeyLabel = _cursorHotkey.Label;
                StatusText = $"Cursor teleport bound to {_cursorHotkey.Label} — keep the game " +
                             "focused and press it to teleport to the cursor.";
                _log.Info($"Teleport: cursor hotkey bound to {_cursorHotkey.Label}");
            }
        }
        else
        {
            _cursorHotkey?.Dispose();
            _cursorHotkey = null;
            CursorHotkeyLabel = "";
        }
    }

    // Fires on the hotkey thread → marshal to the UI thread, then teleport.
    private void OnCursorHotkeyPressed()
    {
        Avalonia.Threading.Dispatcher.UIThread.Post(() =>
        {
            if (CanOperate && TeleportToCursorCommand.CanExecute(null))
            {
                MarkHotkeyFired("Cursor teleport", ran: true);
                _ = TeleportToCursorCommand.ExecuteAsync(null);
            }
            else
            {
                MarkHotkeyFired("Cursor teleport", ran: false);
            }
        });
    }

    partial void OnAutoRefreshChanged(bool value)
    {
        if (value)
        {
            _autoTimer ??= new Avalonia.Threading.DispatcherTimer
            {
                Interval = TimeSpan.FromMilliseconds(500),
            };
            _autoTimer.Tick -= AutoTick;
            _autoTimer.Tick += AutoTick;
            _autoTick = 0;
            _autoTimer.Start();
        }
        else
        {
            _autoTimer?.Stop();
        }
    }

    private async void AutoTick(object? sender, EventArgs e)
    {
        if (!IsConnected) return;
        // Drop this tick if the previous one is still in flight — prevents
        // get_pose / get_markers requests from queueing up behind a slow pipe.
        if (_autoTickBusy) return;
        _autoTickBusy = true;
        try
        {
            // Quiet poll: does NOT toggle IsBusy, so the buttons (bound to
            // CanOperate) don't flicker disabled/enabled twice a second.
            await RefreshPoseQuietAsync();
            // Re-pull markers every ~2s so changes made via CE Lua / global hotkeys
            // (which the UI didn't initiate) show up.
            if (++_autoTick % 4 == 0)
                await RefreshMarkersAsync();
        }
        finally
        {
            _autoTickBusy = false;
        }
    }

    // internal: the test seam for the 0.5s poll, whose timer no test drives. [W2-POSEATTACH-QUIETPOLL]
    internal async Task RefreshPoseQuietAsync()
    {
        try
        {
            var p = await _dump.TeleportGetPoseAsync();
            if (p.Code == TeleportCodes.Ok) ApplyPoseAndMovement(p);
        }
        catch (Exception ex)
        {
            _log.Error("Teleport auto-refresh failed", ex);
        }

        // Auto-update the camera POV alongside the pose. POV is unavailable on
        // games that cook the camera getters out of reflection (TQ2 / Octopath),
        // so on any failure SKIP the update (leave the last good values / "—")
        // rather than clearing or surfacing an error — the pose display stays
        // useful regardless. Separate try/catch so a POV fault never disturbs the
        // pose refresh above.
        try
        {
            var pov = await _dump.TeleportGetPovAsync();
            if (pov.Code == TeleportCodes.Ok) ApplyPov(pov);
        }
        catch (Exception ex)
        {
            _log.Error("Teleport auto-refresh POV failed", ex);
        }
    }

    // ── Commands ───────────────────────────────────────────────────────

    [RelayCommand]
    private async Task RefreshPoseAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var p = await _dump.TeleportGetPoseAsync();
            if (p.Code != TeleportCodes.Ok)
            {
                ClearPoseDisplay();
                StatusText = TeleportCodes.Describe(p.Code);
                return;
            }
            ApplyPoseAndMovement(p);
            // ⚠ SAY WHEN THE NUMBERS ARE NOT WORLD COORDINATES. On an attached pawn
            // (vehicle / mount / moving platform) whose world-space invoke failed, the
            // DLL falls back to the raw RelativeLocation -- parent-relative values that
            // look exactly like a healthy read. Saving them as a marker stores a
            // destination that will teleport the pawn somewhere else entirely.
            // [POSEATTACH-2026-09-10]
            StatusText = p.ParentRelative
                ? $"Pose read ({p.Source}) -- ⚠ PARENT-RELATIVE, not world coordinates: "
                  + "this pawn is attached (vehicle / platform) and the world-space read "
                  + "failed. Do not save these as a marker."
                : $"Pose read ({p.Source}).";
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error("Teleport RefreshPose failed", ex);
        }
        finally { IsBusy = false; }
    }

    /// <summary>Locate the Current Pose's pawn in the Live Walker — reads a fresh
    /// pose to get the live pawn address, then hands it to the GWorld locator
    /// (goto + select). One-click: works even without auto-refresh on. NOT gated
    /// on a C# GWorld-available flag, which can be stale and turn the click into a
    /// silent no-op — the DLL's find_path is the source of truth and the Live
    /// Walker reports reachability via its own status (incl. ok_via_level for
    /// World-Partition / streaming pawns).</summary>
    [RelayCommand]
    private Task LocateCurrentPoseInGWorldAsync() => LocateCurrentPoseAsync(useEngine: false);

    /// <summary>Engine-rooted counterpart of <see cref="LocateCurrentPoseInGWorldAsync"/>.
    /// A pawn is a world actor, usually below GWorld, so this is typically unreachable —
    /// provided for parity (see the tooltip).</summary>
    [RelayCommand]
    private Task LocateCurrentPoseInGameEngineAsync() => LocateCurrentPoseAsync(useEngine: true);

    /// <summary>Locate the pawn's position FVector (RootComponent.RelativeLocation)
    /// in GWorld — lands the Live Walker on the exact location field rather than the
    /// pawn. Reads a fresh pose for the live owner address. GWorld-only: the owning
    /// RootComponent is a normal world sub-object the GWorld graph reaches.</summary>
    [RelayCommand]
    private Task LocatePositionInGWorldAsync() => LocatePoseFieldAsync(PoseLocateKind.Position);

    /// <summary>Locate the pawn's velocity FVector (CharacterMovement.Velocity) in
    /// GWorld — lands on the exact velocity field. Unavailable on pawns with no
    /// CharacterMovement (vehicle / custom-movement framework).</summary>
    [RelayCommand]
    private Task LocateVelocityInGWorldAsync() => LocatePoseFieldAsync(PoseLocateKind.Velocity);

    /// <summary>Locate the pawn's acceleration FVector (CharacterMovement.Acceleration)
    /// in GWorld.</summary>
    [RelayCommand]
    private Task LocateAccelerationInGWorldAsync() => LocatePoseFieldAsync(PoseLocateKind.Acceleration);

    /// <summary>Locate "Speed" in GWorld — Speed has no own field (it is |Velocity|),
    /// so this lands on the Velocity vector it is computed from.</summary>
    [RelayCommand]
    private Task LocateSpeedInGWorldAsync() => LocatePoseFieldAsync(PoseLocateKind.Speed);

    /// <summary>Locate the pawn's rotation (Controller.ControlRotation FRotator) in
    /// GWorld.</summary>
    [RelayCommand]
    private Task LocateRotationInGWorldAsync() => LocatePoseFieldAsync(PoseLocateKind.Rotation);

    private enum PoseLocateKind { Position, Velocity, Acceleration, Speed, Rotation }

    // Shared body for the per-field locate buttons: read a fresh pose, pick the
    // owner+offset of the requested field, and hand it to the value-landing GWorld
    // locator (same path Value Search uses — lands on the field, not just the
    // owning component). Speed has no own field → lands on Velocity.
    private async Task LocatePoseFieldAsync(PoseLocateKind kind)
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var p = await _dump.TeleportGetPoseAsync();
            if (p.Code != TeleportCodes.Ok)
            {
                StatusText = TeleportCodes.Describe(p.Code);
                return;
            }
            ApplyPoseAndMovement(p);

            string what, owner, field;
            int offset;
            switch (kind)
            {
                case PoseLocateKind.Velocity:
                case PoseLocateKind.Speed:
                    what = kind == PoseLocateKind.Speed ? "speed (Velocity vector)" : "velocity";
                    if (!p.HasMovement || !p.HasVelAddr)
                    {
                        StatusText = "No velocity vector to locate (this pawn has no CharacterMovement).";
                        return;
                    }
                    owner = p.VelOwnerAddr; offset = p.VelFieldOffset; field = p.VelFieldName;
                    break;
                case PoseLocateKind.Acceleration:
                    what = "acceleration";
                    if (!p.HasMovement || !p.HasAccAddr)
                    {
                        StatusText = "No acceleration vector to locate (this pawn has no CharacterMovement).";
                        return;
                    }
                    owner = p.AccOwnerAddr; offset = p.AccFieldOffset; field = p.AccFieldName;
                    break;
                case PoseLocateKind.Rotation:
                    what = "rotation";
                    if (!p.HasRotAddr)
                    {
                        StatusText = "No rotation field to locate (ControlRotation unresolved).";
                        return;
                    }
                    owner = p.RotOwnerAddr; offset = p.RotFieldOffset; field = p.RotFieldName;
                    break;
                default: // Position
                    what = "position";
                    if (!p.HasLocAddr)
                    {
                        StatusText = "No position vector to locate (location field unresolved).";
                        return;
                    }
                    owner = p.LocOwnerAddr; offset = p.LocFieldOffset; field = p.LocFieldName;
                    break;
            }
            StatusText = $"Locating {what} {owner}+0x{offset:X} in GWorld…";
            LocateValueInGWorld?.Invoke(owner, offset, field);
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error($"Teleport LocatePoseField ({kind}) failed", ex);
        }
        finally { IsBusy = false; }
    }

    /// <summary>Locate the camera's POV Location FVector (CameraCachePrivate.POV.
    /// Location on the PlayerCameraManager) in GWorld.</summary>
    [RelayCommand]
    private Task LocateCameraLocationInGWorldAsync() => LocateCameraFieldAsync(CameraLocateKind.Location);

    /// <summary>Locate the camera's POV Rotation FRotator in GWorld.</summary>
    [RelayCommand]
    private Task LocateCameraRotationInGWorldAsync() => LocateCameraFieldAsync(CameraLocateKind.Rotation);

    /// <summary>Locate the camera's FOV float (CameraCachePrivate.POV.FOV) in GWorld.</summary>
    [RelayCommand]
    private Task LocateCameraFovInGWorldAsync() => LocateCameraFieldAsync(CameraLocateKind.Fov);

    private enum CameraLocateKind { Location, Rotation, Fov }

    private async Task LocateCameraFieldAsync(CameraLocateKind kind)
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var pov = await _dump.TeleportGetPovAsync();
            if (pov.Code != TeleportCodes.Ok)
            {
                StatusText = $"Get POV: {TeleportCodes.Describe(pov.Code)}";
                return;
            }
            ApplyPov(pov);

            string what, owner = pov.CamOwnerAddr, field;
            int offset;
            switch (kind)
            {
                case CameraLocateKind.Rotation:
                    what = "camera rotation";
                    if (!pov.HasCamRotAddr)
                    {
                        StatusText = "No camera rotation field to locate (cached-POV layout not reflected).";
                        return;
                    }
                    offset = pov.CamRotFieldOffset; field = pov.CamRotFieldName;
                    break;
                case CameraLocateKind.Fov:
                    what = "camera FOV";
                    if (!pov.HasCamFovAddr)
                    {
                        StatusText = "No camera FOV field to locate (cached-POV layout not reflected).";
                        return;
                    }
                    offset = pov.CamFovFieldOffset; field = pov.CamFovFieldName;
                    break;
                default: // Location
                    what = "camera location";
                    if (!pov.HasCamLocAddr)
                    {
                        StatusText = "No camera location field to locate (cached-POV layout not reflected).";
                        return;
                    }
                    offset = pov.CamLocFieldOffset; field = pov.CamLocFieldName;
                    break;
            }
            StatusText = $"Locating {what} {owner}+0x{offset:X} in GWorld…";
            LocateValueInGWorld?.Invoke(owner, offset, field);
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error($"Teleport LocateCameraField ({kind}) failed", ex);
        }
        finally { IsBusy = false; }
    }

    private async Task LocateCurrentPoseAsync(bool useEngine)
    {
        if (!IsConnected) return;
        string root = useEngine ? "GameEngine" : "GWorld";
        try
        {
            IsBusy = true;
            ClearError();
            var p = await _dump.TeleportGetPoseAsync();
            if (p.Code != TeleportCodes.Ok)
            {
                StatusText = TeleportCodes.Describe(p.Code);
                return;
            }
            ApplyPoseAndMovement(p);
            if (!p.HasPawnAddr)
            {
                StatusText = "No pawn to locate (the current pose has no resolved pawn address).";
                return;
            }
            StatusText = $"Locating pawn {p.PawnAddr} in {root}…";
            if (useEngine) LocateInGameEngine?.Invoke(p.PawnAddr);
            else           LocateInGWorld?.Invoke(p.PawnAddr);
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error($"Teleport LocateCurrentPose ({root}) failed", ex);
        }
        finally { IsBusy = false; }
    }

    /// <summary>Read the on-screen camera POV (location / rotation / FOV) — this
    /// is the APlayerCameraManager view, distinct from the pawn pose above. On
    /// games that drive the camera independently of the pawn (HD-2D / fixed-view)
    /// the two diverge. Read-only: there is no Set POV (the view is recomputed
    /// every tick). Use the Debug Camera buttons to actually move the camera.</summary>
    [RelayCommand]
    private async Task GetPovAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var pov = await _dump.TeleportGetPovAsync();
            if (pov.Code != TeleportCodes.Ok)
            {
                ClearPovDisplay();
                StatusText = $"Get POV: {TeleportCodes.Describe(pov.Code)}";
                return;
            }
            ApplyPov(pov);
            StatusText = "Camera POV read.";
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error("Teleport GetPov failed", ex);
        }
        finally { IsBusy = false; }
    }

    [RelayCommand]
    private async Task SaveMarkerAsync(int slot)
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var p = await _dump.TeleportSaveMarkerAsync(slot);
            if (p.Code != TeleportCodes.Ok)
            {
                StatusText = $"Save marker {slot + 1}: {TeleportCodes.Describe(p.Code)}";
                return;
            }
            ApplyPose(p);
            UpdateMarkerRow(slot, p);
            // [W2-MARKER-PARENTREL] The save the pose card warns against now says so where it happens, and
            // ([TELEPORT-RECALL-PARENTREL]) that Recall and Force will refuse it.
            StatusText = p.ParentRelative
                ? MarkerSavedParentRelativeText(slot + 1)
                : $"Marker {slot + 1} saved.";
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error($"Teleport SaveMarker {slot} failed", ex);
        }
        finally { IsBusy = false; }
    }

    [RelayCommand]
    private Task RecallMarkerAsync(int slot) => RecallInternalAsync(slot, force: false);

    [RelayCommand]
    private Task ForceRecallMarkerAsync(int slot) => RecallInternalAsync(slot, force: true);

    private async Task RecallInternalAsync(int slot, bool force)
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var r = await _dump.TeleportRecallMarkerAsync(slot, force);
            if (r.Code == TeleportCodes.MapMismatch)
            {
                StatusText = $"Marker {slot + 1} saved on '{r.MarkerMap}', you're on " +
                             $"'{r.CurrentMap}' — press Force to recall anyway.";
                return;
            }
            if (r.Code == TeleportCodes.ParentRelative)   // [TELEPORT-RECALL-PARENTREL] Force too: no override exists
            {
                StatusText = RecallParentRelativeText(force, slot + 1);
                return;
            }
            if (r.Code != TeleportCodes.Ok)
            {
                StatusText = $"Recall {slot + 1}: {TeleportCodes.Describe(r.Code)}";
                return;
            }
            await RefreshCurrentMapAsync();   // [TPCOORD-DIST-STALE-2026-12-30]
            StatusText = r.Tier == TeleportCodes.TierNotThere ? TeleportCodes.NotThereText($"marker {slot + 1}")
                : r.Tier == 2
                ? $"Recalled to marker {slot + 1} (raw write — game may snap back)."
                : $"Recalled to marker {slot + 1}.";
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error($"Teleport Recall {slot} failed", ex);
        }
        finally { IsBusy = false; }
    }

    [RelayCommand]
    private async Task ClearMarkerAsync(int slot)
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            await _dump.TeleportClearMarkerAsync(slot);
            var row = Markers[slot];
            row.Valid = false;
            row.ParentRelative = false;
            row.Summary = "(empty)";
            StatusText = $"Marker {slot + 1} cleared.";
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error($"Teleport ClearMarker {slot} failed", ex);
        }
        finally { IsBusy = false; }
    }

    [RelayCommand]
    private async Task RecallLastAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var r = await _dump.TeleportRecallLastAsync();
            if (r.Code == TeleportCodes.EmptyMarker)
            {
                StatusText = LastEmptyText;
                return;
            }
            if (r.Code != TeleportCodes.Ok)
            {
                StatusText = $"Recall last: {TeleportCodes.Describe(r.Code)}";
                return;
            }
            await RefreshCurrentMapAsync();   // [TPCOORD-DIST-STALE-2026-12-30]
            StatusText = r.Tier == TeleportCodes.TierNotThere ? TeleportCodes.NotThereText("the last position")
                : r.Tier == 2
                ? "Recalled to last position (raw write — game may snap back)."
                : "Recalled to last position.";
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error("Teleport RecallLast failed", ex);
        }
        finally { IsBusy = false; }
    }

    [RelayCommand]
    private async Task TeleportToCursorAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var r = await _dump.TeleportToCursorAsync(ZOffset, TraceChannel, FallbackToCenter);
            if (r.Code != TeleportCodes.Ok)
            {
                StatusText = $"Cursor teleport: {TeleportCodes.Describe(r.Code)}";
                return;
            }
            await RefreshCurrentMapAsync();   // [TPCOORD-DIST-STALE-2026-12-30]
            string where = r.UsedCenter ? "screen center" : "cursor";
            StatusText = r.Tier == TeleportCodes.TierNotThere ? TeleportCodes.NotThereText($"the {where}")
                : r.Tier == 2
                ? $"Teleported to {where} (raw write — game may snap back)."
                : $"Teleported to {where}.";
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error("Teleport ToCursor failed", ex);
        }
        finally { IsBusy = false; }
    }

    [RelayCommand]
    private async Task CopyAsBugItGoAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var p = await _dump.TeleportGetPoseAsync();
            if (p.Code != TeleportCodes.Ok)
            {
                StatusText = TeleportCodes.Describe(p.Code);
                return;
            }
            ApplyPoseAndMovement(p);
            if (p.ParentRelative)
            {
                // [TELEPORT-BUGITGO-PARENTREL] The string cannot carry the flag, and whatever reads it takes it for
                // world coordinates. The Run field is emptied too, not left holding an older string that the
                // `bugitgo` hotkey would then fire.
                BugItGoInput = "";
                StatusText = BugItParentRelativeText;
                return;
            }
            string s = string.Format(CultureInfo.InvariantCulture,
                "BugItGo {0:0.000} {1:0.000} {2:0.000}", p.X, p.Y, p.Z);
            // Paste straight into the Run field so the user can fire BugItGo
            // immediately, and keep the clipboard copy for pasting elsewhere.
            BugItGoInput = s;
            bool copied = await _platform.CopyToClipboardAsync(s);
            StatusText = copied ? $"BugIt: {s} (copied + filled the Run field)." : BugItNotCopiedText(s);
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error("Teleport CopyAsBugItGo failed", ex);
        }
        finally { IsBusy = false; }
    }

    [RelayCommand]
    private async Task RunBugItGoAsync()
    {
        if (!IsConnected) return;
        if (string.IsNullOrWhiteSpace(BugItGoInput))
        {
            StatusText = "BugItGo field is empty — press 'Copy as BugItGo' to capture " +
                         "the current pose, or paste coordinates first.";
            return;
        }
        if (!BugItGoParser.TryParse(BugItGoInput, out var t) || t is null)
        {
            StatusText = "Could not parse — expected 'BugItGo X Y Z', 'X Y Z', or a " +
                         "?BugLoc=(...)?BugRot=(...) string.";
            return;
        }
        try
        {
            IsBusy = true;
            ClearError();
            var r = await _dump.TeleportRecallExplicitAsync(
                t.X, t.Y, t.Z, t.Pitch, t.Yaw, t.Roll);
            if (r.Code != TeleportCodes.Ok)
            {
                StatusText = $"BugItGo: {TeleportCodes.Describe(r.Code)}";
                return;
            }
            await RefreshCurrentMapAsync();   // [TPCOORD-DIST-STALE-2026-12-30]
            StatusText = r.Tier == TeleportCodes.TierNotThere
                ? TeleportCodes.NotThereText($"({t.X:0.0}, {t.Y:0.0}, {t.Z:0.0})")
                : r.Tier == 2
                ? $"Teleported to ({t.X:0.0}, {t.Y:0.0}, {t.Z:0.0}) (raw write)."
                : $"Teleported to ({t.X:0.0}, {t.Y:0.0}, {t.Z:0.0}).";
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error("Teleport RunBugItGo failed", ex);
        }
        finally { IsBusy = false; }
    }

    // ── Debug Camera (deterministic force on/off, shared with Console) ──

    /// <summary>Map the DLL result (1=on, 0=off, -1=unknown, -5=toggle queued, -6=not sent, -17=ON refused) onto the
    /// badge. A queued toggle's badge depends on its direction, so a Force OFF says <paramref name="forcingOff"/>.</summary>
    private void ApplyDebugCameraState(int state, bool forcingOff = false)
        => (DebugCameraState, DebugCameraBadgeColor) = state switch
        {
            1  => ("ON",      "#4EC9B0"),   // green — active
            0  => ("OFF",     "#999999"),   // grey — inactive
            // [DEBUGCAM-FORCEON-CDO] A refused ON read the camera OFF first ("already ON" answers before it).
            Constants.DebugCameraNoLiveCheatManagerResult => ("OFF", "#999999"),
            // [DEBUGCAM-QUEUED-OFF-NOESCALATE] A queued OFF is no OFF on its way: the DLL queues it only after reading
            // the camera ON, the toggle has not run, and on stock UE 4.18-5.7 it leaves the camera on.
            Constants.DebugCameraToggleQueuedResult when forcingOff => ("ON", "#4EC9B0"),
            // [W3-DEBUGCAM-QUEUED] A queued ON is neither ON nor OFF yet, and not "unknown": the toggle will run.
            Constants.DebugCameraToggleQueuedResult => ("Queued", "#D7BA7D"),   // amber — pending
            // [DBGCAM-OFF-OVER-QUEUED-ON] Nothing was sent; the earlier toggle of the other direction is still queued. An
            // OFF over a queued ON shows what the ON showed; an ON over a queued OFF shows the camera that is still on.
            Constants.DebugCameraToggleBlockedResult when forcingOff => ("Queued", "#D7BA7D"),
            Constants.DebugCameraToggleBlockedResult => ("ON", "#4EC9B0"),
            _  => ("Unknown", "#888888"),
        };

    [RelayCommand]
    private Task ForceDebugCameraOnAsync()  => ForceDebugCameraAsync(wantOn: true);

    [RelayCommand]
    private Task ForceDebugCameraOffAsync() => ForceDebugCameraAsync(wantOn: false);

    /// <summary>↻ — re-read and display the live Debug Camera state.</summary>
    [RelayCommand]
    private async Task RefreshDebugCameraAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var state = await _dump.GetDebugCameraStateAsync();
            ApplyDebugCameraState(state);
            StatusText = state switch
            {
                1 => "Debug Camera is ON.",
                0 => "Debug Camera is OFF.",
                // [DEBUGCAM-FORCEON-CDO] -1 is a read that failed, never the no-live-CheatManager case.
                _ => DebugCameraText.StateUnknownText,
            };
        }
        catch (Exception ex)
        {
            ApplyDebugCameraState(-1);
            SetError(ex);
            _log.Error("Teleport RefreshDebugCamera failed", ex);
        }
        finally { IsBusy = false; }
    }

    /// <summary>Deterministic enable/disable — delegates to the DLL
    /// (set_debug_camera), which reads state, toggles only when needed, and on a
    /// disable the game's stripped ToggleDebugCamera can't honour, switches the
    /// local player's controller back to the original PlayerController. Idempotent.</summary>
    private async Task ForceDebugCameraAsync(bool wantOn)
    {
        if (!IsConnected) return;
        var want = wantOn ? "ON" : "OFF";
        try
        {
            IsBusy = true;
            ClearError();
            var set = await _dump.SetDebugCameraDetailedAsync(wantOn);
            var state = set.State;
            ApplyDebugCameraState(state, forcingOff: !wantOn);
            StatusText = DebugCameraText.WithTemplateNote(state switch
            {
                1 when wantOn  => "✓ Debug Camera forced ON.",
                0 when !wantOn => "✓ Debug Camera forced OFF.",
                // [DEBUGCAM-FORCEON-CDO] -1 is a failure; no live CheatManager is -17, and only an ON gets it.
                -1 => DebugCameraText.ForceFailed(wantOn),
                Constants.DebugCameraNoLiveCheatManagerResult => DebugCameraText.NoLiveCheatManagerText,
                // [W3-DEBUGCAM-QUEUED] Not a failure. [DEBUGCAM-QUEUED-OFF-NOESCALATE] But only a queued ON will still
                // take; a queued OFF does not turn the camera off -- DebugCameraText says why.
                Constants.DebugCameraToggleQueuedResult => DebugCameraText.Queued(wantOn),
                Constants.DebugCameraToggleBlockedResult => DebugCameraText.Blocked(wantOn),
                _  => $"⚠ Force {want}: state is now {(state == 1 ? "ON" : "OFF")} " +
                      "— the game may re-drive the camera.",
            }, set.NonStaticOnTemplate);
        }
        catch (Exception ex)
        {
            SetError(ex);
            StatusText = $"Force {want} failed: {ex.Message}";
            _log.Error($"Teleport ForceDebugCamera({want}) failed", ex);
        }
        finally { IsBusy = false; }
    }

    // ── God Mode (force AActor.bCanBeDamaged, Solitar) ─────────────────

    /// <summary>Map the DLL tri-state (1=immune, 0=can be damaged, &lt;0=unknown)
    /// onto the badge. Kept for the disconnect reset and as the fallback when only
    /// the collapsed <c>get_god_mode</c> value is available.</summary>
    private void ApplyGodModeState(int state)
        => (GodModeState, GodModeBadgeColor) = state switch
        {
            1 => ("ON",      "#4EC9B0"),   // green — immune
            0 => ("OFF",     "#999999"),   // grey — can be damaged
            _ => ("Unknown", "#888888"),
        };

    /// <summary>
    /// Badge from the FULL state. <c>get_god_mode</c> returns one number and
    /// therefore cannot separate three genuinely different situations, each of
    /// which would otherwise render as a flat "OFF" or "Unknown":
    ///
    /// <list type="bullet">
    /// <item><b>ON (pending)</b> — the user enabled it, but no canonical
    /// <c>bCanBeDamaged</c> has been resolved yet (no pawn in the world). The hold
    /// is armed and will apply on spawn. On the one number alone the badge reads "Unknown".</item>
    /// <item><b>ON (not held)</b> — the pawn currently reads immune, but WE are not
    /// the reason: nothing was requested. Reporting a plain "ON" would credit the
    /// tool for a state it is not maintaining, and the badge would then go "off"
    /// by itself when the game changed it back.</item>
    /// <item><b>ON (contested)</b> — the hold IS engaged and resolvable, and the
    /// game just won the drift race this instant. The re-assert worker will take it
    /// back. On the one number alone the badge reads "OFF", i.e. identical to never
    /// having enabled it — the same conflation this method exists to remove.</item>
    /// </list>
    /// </summary>
    private void ApplyProtectState(ProtectState st)
    {
        (GodModeState, GodModeBadgeColor) = (st.Want, st.Live, st.Resolvable) switch
        {
            (1, 1, _)     => ("ON",             "#4EC9B0"),  // green — asked for it, holding it
            (1, _, false) => ("ON (pending)",   "#E0A050"),  // amber — armed, nothing to write to yet
            (1, 0, true)  => ("ON (contested)", "#E0A050"),  // amber — engaged, drifted this instant
            (0, 1, _)     => ("ON (not held)",  "#E0A050"),  // amber — immune, but not by us
            (0, 0, _)     => ("OFF",            "#999999"),  // grey  — off and damageable
            _             => ("Unknown",        "#888888"),  // no pawn and nothing requested
        };
    }

    [RelayCommand]
    private Task ForceGodModeOnAsync()  => ForceGodModeAsync(wantOn: true);

    [RelayCommand]
    private Task ForceGodModeOffAsync() => ForceGodModeAsync(wantOn: false);

    /// <summary>↻ — re-read and display the live God Mode state.</summary>
    [RelayCommand]
    private async Task RefreshGodModeAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var st = await _dump.GetProtectStateAsync();
            ApplyProtectState(st);
            StatusText = (st.Want, st.Live, st.Resolvable) switch
            {
                (1, 1, _)     => "God Mode is ON (bCanBeDamaged = false).",
                (1, _, false) => "God Mode is ON but not applied yet — no pawn resolved. " +
                                 "It engages as soon as one spawns.",
                (1, 0, true)  => "God Mode is ON and engaged; the game just reset the flag — " +
                                 "the re-assert worker will take it back.",
                (0, 1, _)     => "Damage is off, but not because of us — nothing is being held.",
                (0, 0, _)     => "God Mode is OFF.",
                _             => "God Mode state unknown — enter gameplay so a pawn spawns, then ↻.",
            };
        }
        catch (Exception ex)
        {
            ApplyGodModeState(-1);
            SetError(ex);
            _log.Error("Teleport RefreshGodMode failed", ex);
        }
        finally { IsBusy = false; }
    }

    /// <summary>Force God Mode on/off — delegates to the DLL (set_god_mode), which
    /// resolves the pawn, writes bCanBeDamaged, and runs a re-assert worker so the
    /// flag survives respawns. Idempotent.</summary>
    private async Task ForceGodModeAsync(bool wantOn)
    {
        if (!IsConnected) return;
        var want = wantOn ? "ON" : "OFF";
        try
        {
            IsBusy = true;
            ClearError();
            var state = await _dump.SetGodModeAsync(wantOn);
            // Land the toggle on the SAME map as ↻. set_god_mode
            // returns only the observed value, so a force-ON with no pawn yet comes
            // back < 0, and on its own would badge "Unknown" — the request itself is
            // what the user needs to see reflected. `want` is known here without a
            // second round-trip, and `resolvable` follows from a readable state.
            ApplyProtectState(new ProtectState
            {
                Want       = wantOn ? 1 : 0,
                Live       = state,
                Resolvable = state >= 0,
            });
            StatusText = state switch
            {
                1 when wantOn  => "✓ God Mode forced ON (bCanBeDamaged = false).",
                0 when !wantOn => "✓ God Mode forced OFF.",
                1 when !wantOn => Res.Get("str.TP.StGodModeOffGameOwn"),
                Constants.OverrideHeldWriteFailedResult => Res.Format("str.TP.StGodModeNotWritten", want, state),
                // An OFF is stored nowhere [GODMODE-OFF-NO-PAWN-2026-12-29].
                < 0 when !wantOn => Res.Get("str.TP.StGodModeOffNoPawn"),
                < 0 => $"Force {want}: no pawn / unreadable (enter gameplay first) — " +
                       "the flag will apply once a pawn exists.",
                _  => $"⚠ Force {want}: state is now {(state == 1 ? "ON" : "OFF")}.",
            };
        }
        catch (Exception ex)
        {
            SetError(ex);
            StatusText = $"God Mode force {want} failed: {ex.Message}";
            _log.Error($"Teleport ForceGodMode({want}) failed", ex);
        }
        finally { IsBusy = false; }
    }

    /// <summary>Deliver a self-contained CE AA toggle script (tick = ON, untick =
    /// OFF) that drives God Mode through the DLL mailbox (CMD_PROTECT) — pushed
    /// straight into CE via AOBMaker when connected, else copied to the clipboard as
    /// paste-able CE memory-record XML (a bare AA body can't be pasted into a
    /// record). Same delivery as the Global-Pointer records.</summary>
    [RelayCommand]
    private Task CopyGodModeScriptAsync()
        => PushOrCopyToggleScriptAsync(
            "God Mode (toggle)", UE5DumpUI.Services.ProtectionScriptGenerator.Generate());

    // ── Player stealth meter (Solide via find_stealth_meter + force_field) ──
    /// <summary>Badge: "Holding @0" (green) / "Armed @0" (amber: held as soon as an
    /// instance spawns) / "Off" / "Ready" / "Not found" (amber) / "Unknown". The meter
    /// is auto-found on the local pawn + its owned
    /// components (keyword-scored numeric field) and held at 0 by the DLL's
    /// force-and-hold worker — the honest, per-game subset of "enemies can't detect
    /// you" (there is no universal detection bool; docs/godmode-spec.md §3.2).</summary>
    [ObservableProperty] private string _stealthState = "Off";
    [ObservableProperty] private string _stealthBadgeColor = "#999999";
    /// <summary>Readout of the field Detect locked onto (class::field = value), so
    /// the user can verify the auto-find picked the right meter before holding it.</summary>
    [ObservableProperty] private string _stealthFieldText = "—";

    /// <summary>Badge text while the meter is held at 0 on at least one live instance. What the card releases is
    /// decided by <see cref="_stealthArmed"/>, not by this text: other answers overwrite the badge while the DLL's job
    /// runs on.</summary>
    private const string StealthHoldingState = "Holding @0";

    /// <summary>Badge text while the DLL keeps the card's hold armed with no live instance to write: Solide applies it
    /// as soon as one spawns.</summary>
    private const string StealthArmedState = "Armed @0";

    /// <summary>[EXPOFF-ROUND3-PAUSED] The DLL keeps a hold job on <see cref="_stealthCandidate"/> that this card set,
    /// or that the connect prime claimed as the meter's: what Reset releases, what Detect leaves alone, and what the
    /// experimental teardown releases. Its own flag because Solide keeps a job the card's answer does not say is
    /// holding -- one that matched no instance yet, and an armed one whose re-arm was refused.</summary>
    private bool _stealthArmed;
    /// <summary>[EXPOFF-ROUND3-PAUSED] Since the connect, the prime read the DLL's holds, and no Hold has lost its answer
    /// since (one may have armed a job the card never heard of): only then is <see cref="_stealthArmed"/> the whole
    /// story, so a teardown may pay its debt. A later Hold does not restore it -- Detect may have moved the candidate
    /// off a lost one's field -- the next connect's prime does.</summary>
    private bool _stealthKnown;
    /// <summary>[STEALTH-RESET-STALE-HELD] The DLL said no stealth hold exists, so Reset sends nothing: from a read of
    /// its forced fields or an answered release, and cleared again whenever a hold may exist (the holders poll seeing
    /// one on the meter among them). Narrower than <see cref="_stealthKnown"/>, which a prime that saw a forced field
    /// it could not match also sets, over a hold Solide may still run. Detect does not change it: it only reads.
    /// </summary>
    private bool _stealthNoneHeld;

    /// <summary>[A4-STEALTH-PRIME] The Stealth card's hold badge, in the shape every other card's badge has
    /// (<c>Apply&lt;X&gt;State</c>, which gate 17d reads): -1 Unknown, 0 Off, 1 Holding. A badge set with a bare tuple
    /// is invisible to that gate, and an "Off" set that way claims what nothing checked while Solide may still hold.</summary>
    private void ApplyStealthState(int state)
        => (StealthState, StealthBadgeColor) = state switch
        {
            1 => (StealthHoldingState, "#4EC9B0"),
            0 => ("Off", "#999999"),
            _ => ("Unknown", "#999999"),
        };

    /// <summary>The auto-found candidate held at 0 (null until Detect finds one).</summary>
    private UE5DumpUI.Models.StealthCandidate? _stealthCandidate;

    /// <summary>Auto-find the player's stealth/noise/visibility meter (read-only).
    /// Loads the top candidate into the readout for the user to verify.</summary>
    [RelayCommand]
    private async Task DetectStealthMeterAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var found = await _dump.FindStealthMeterDetailedAsync();
            var cands = found.Candidates;
            // [SOLIDE-RELATED-STOPS] Said after whichever line below: a meter past where the search stopped is missed.
            var stopped = Helpers.StealthText.StopsClause(found.Stops);
            // [EXPOFF-ROUND3-PAUSED] While a hold is armed, the held meter is what Reset and the experimental teardown
            // release, so Detect only reads: overwritten, they would release the newly found field or none while Solide
            // goes on forcing the meter.
            if (_stealthArmed && _stealthCandidate is { } held)
            {
                var now = cands.FirstOrDefault(c => c.ClassName == held.ClassName && c.FieldName == held.FieldName);
                if (now != null) StealthFieldText = $"{held.ClassName}::{held.FieldName} = {now.Current:0.###} (held)";
                StatusText = Res.Format("str.TP.StDetectWhileHolding", held.FieldName, cands.Count) + stopped;
                return;
            }
            if (cands.Count == 0)
            {
                _stealthCandidate = null;
                StealthFieldText = "—";
                (StealthState, StealthBadgeColor) = ("Not found", "#C9A04E");
                StatusText = "No stealth/visibility meter auto-found on the player pawn. " +
                             "Search Property Search (e.g. 'visib', 'detect', 'noise', 'aware') " +
                             "and Force → a numeric field to 0 instead." + stopped;
                return;
            }
            var top = cands[0];
            _stealthCandidate = top;
            StealthFieldText = $"{top.ClassName}::{top.FieldName} = {top.Current:0.###}";
            (StealthState, StealthBadgeColor) = ("Ready", "#888888");
            StatusText = $"Found {cands.Count} candidate(s). Top: {top.FieldName} (score {top.Score}). " +
                         "Verify it, then Hold @0." + stopped;
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error("Teleport DetectStealthMeter failed", ex);
        }
        finally { IsBusy = false; }
    }

    /// <summary>Hold the detected meter at 0 across live instances of its class.</summary>
    [RelayCommand]
    private async Task HoldStealthAsync()
    {
        if (!IsConnected) return;
        if (_stealthCandidate == null) { StatusText = "Detect a meter first."; return; }
        var c = _stealthCandidate;
        try
        {
            IsBusy = true;
            ClearError();
            _stealthNoneHeld = false;   // from here a hold may exist, whatever the answer
            var r = await _dump.ForceFieldAsync(c.ClassName, c.FieldName, "numeric", 0);
            if (r.Code < 0)
            {
                // Refused. Solide drops a new job it refused but keeps one already armed (it was asked to re-arm the
                // hold, not to remove it), so the card's own hold, if it had one, still runs and stays its to release.
                if (_stealthArmed)
                {
                    StatusText = Res.Format("str.TP.StRearmRefused", r.Code, c.FieldName);
                    return;
                }
                (StealthState, StealthBadgeColor) = ("Not found", "#C9A04E");
                StatusText = $"Hold failed: DLL error {r.Code}.";
                return;
            }
            // Code 0: Solide kept the job, whatever it holds this instant (as Property Search's Force).
            _stealthArmed = true;
            if (r.Held == 0)
            {
                (StealthState, StealthBadgeColor) = (StealthArmedState, "#E0A050");
                StatusText = Res.Format("str.TP.StArmed", c.FieldName, c.ClassName)
                    // [LISTINSTANCES-KEEPS-TEMPLATES] Property Search's note, when only templates of the class exist.
                    + ForceText.TemplatesOnlySuffix(c.ClassName, r.TemplatesSkipped);
                return;
            }
            (StealthState, StealthBadgeColor) = (StealthHoldingState, "#4EC9B0");
            // A capped pool makes the "you are minimal to detection" claim false for the
            // instances past the cap, so it must not be stated unqualified.
            StatusText = r.Truncated
                ? $"✓ Holding {c.FieldName} = 0 on {r.Held} instance(s) — but the instance pool hit its cap, so more live instances of {c.ClassName} (or a subclass) exist UNHELD and can still detect you."
                : $"✓ Holding {c.FieldName} = 0 on {r.Held} instance(s) — you are minimal to detection that reads this meter.";
        }
        catch (Exception ex)
        {
            _stealthKnown = false;   // the request may have reached Solide and armed a job
            SetError(ex);
            _log.Error("Teleport HoldStealth failed", ex);
        }
        finally { IsBusy = false; }
    }

    /// <summary>Release the hold (restore the captured base) and reset the badge.</summary>
    [RelayCommand]
    private Task ResetStealthAsync() => ReleaseStealthAsync();

    /// <returns>Whether the DLL answered, which a teardown needs of every OFF it sends before it pays its debt.</returns>
    private async Task<bool> ReleaseStealthAsync()
    {
        if (!IsConnected) return false;
        try
        {
            IsBusy = true;
            ClearError();
            var c = _stealthCandidate;
            if (_stealthNoneHeld)
            {
                // There is nothing to release. A reset_field sent now would be answered OK for a job that never
                // existed, and read as "Released".
                StatusText = StealthNothingHeldText;
                return true;   // nothing was sent, so nothing failed to land
            }
            if (c == null)
            {
                // [STEALTH-RESET-STALE-HELD] No meter is known to the card: none detected yet, or a reconnect whose
                // prime could not match a forced field to one (a loading screen has no candidates). Nothing is sent,
                // so the badge keeps what the card knew -- "Off" would be a claim over a hold Solide may still run.
                StatusText = StealthNothingText;
                return true;   // nothing was sent, so nothing failed to land
            }
            await _dump.ResetFieldAsync(c.ClassName, c.FieldName);
            _stealthArmed = false;
            _stealthNoneHeld = true;
            (StealthState, StealthBadgeColor) = ("Off", "#999999");
            // [STEALTH-RESET-STALE-HELD] The readout named the hold ("= 0 (held)"); after a release it keeps the meter's
            // name and drops a value it no longer knows.
            StealthFieldText = $"{c.ClassName}::{c.FieldName}";
            StatusText = StealthReleasedText;
            return true;
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error("Teleport ResetStealth failed", ex);
            return false;
        }
        finally { IsBusy = false; }
    }

    // ── Foreground lock (keep game thread alive when unfocused, Grausam) ──

    /// <summary>Map the DLL state (1=on, 0=off, &lt;0=error/unknown) onto the badge.</summary>
    private void ApplyForegroundLockState(int state)
    {
        _foregroundLockOn = state == 1;
        _foregroundKnown = state is 0 or 1;
        (ForegroundLockState, ForegroundLockBadgeColor) = state switch
        {
            1 => ("ON",      "#4EC9B0"),   // green — game always sees itself as foreground
            0 => ("OFF",     "#999999"),   // grey — normal (idles/pauses when unfocused)
            _ => ("Unknown", "#888888"),
        };
    }

    /// <summary>[EXPOFF-TEARDOWN] The lock was last read or set ON: the connect-time teardown turns it off only then
    /// (<see cref="TearDownAfterConnectPrimeAsync"/>).</summary>
    private bool _foregroundLockOn;
    /// <summary>[EXPOFF-ROUND3-PAUSED] The lock's last reading was a reply that said ON or OFF: a connect teardown that
    /// left it alone on any other may not pay its debt, as the hook may hold.</summary>
    private bool _foregroundKnown;

    [RelayCommand]
    private Task ForceForegroundLockOnAsync()  => ForceForegroundLockAsync(wantOn: true);

    [RelayCommand]
    private Task ForceForegroundLockOffAsync() => ForceForegroundLockAsync(wantOn: false);

    /// <summary>↻ — re-read and display the live foreground-lock state.</summary>
    [RelayCommand]
    private async Task RefreshForegroundLockAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var state = await _dump.GetForegroundLockAsync();
            ApplyForegroundLockState(state);
            StatusText = state == 1 ? "Foreground lock is ON" : "Foreground lock is OFF";
        }
        catch (Exception ex)
        {
            ApplyForegroundLockState(-1);
            SetError(ex);
            _log.Error("Teleport RefreshForegroundLock failed", ex);
        }
        finally { IsBusy = false; }
    }

    /// <summary>Enable/disable the foreground lock — the DLL hooks
    /// GetForegroundWindow so the game never idles/pauses on focus loss. Idempotent.</summary>
    /// <returns>Whether the DLL answered the lock is now as asked, which a teardown needs of its OFF before it pays its
    /// debt.</returns>
    private async Task<bool> ForceForegroundLockAsync(bool wantOn)
    {
        if (!IsConnected) return false;
        string want = wantOn ? "ON" : "OFF";
        try
        {
            IsBusy = true;
            ClearError();
            var state = await _dump.SetForegroundLockAsync(wantOn);
            ApplyForegroundLockState(state);
            StatusText = state switch
            {
                1 => "Foreground lock ON — game stays awake when unfocused",
                0 => "Foreground lock OFF",
                _ => $"Foreground lock {want} failed (hook error {state})",
            };
            return state == (wantOn ? 1 : 0);
        }
        catch (Exception ex)
        {
            SetError(ex);
            StatusText = $"Foreground lock {want} failed: {ex.Message}";
            _log.Error($"Teleport ForceForegroundLock({want}) failed", ex);
            return false;
        }
        finally { IsBusy = false; }
    }

    /// <summary>Deliver a self-contained CE AA toggle script (tick = ON, untick =
    /// OFF) that drives Keep Foreground through the DLL mailbox (CMD_FOREGROUND) —
    /// pushed straight into CE via AOBMaker when connected, else copied to the
    /// clipboard as paste-able CE memory-record XML. Same delivery as the
    /// Global-Pointer records.</summary>
    [RelayCommand]
    private Task CopyForegroundLockScriptAsync()
        => PushOrCopyToggleScriptAsync(
            "Keep Foreground (toggle)", UE5DumpUI.Services.ForegroundScriptGenerator.Generate());

    // ── Global pointers (CE) — DLL-invoke GWorld / GameEngine ──────────

    /// <summary>Add a stateful CE record that asks the injected DLL for the live
    /// GWorld instance (UWorld*) and registers it as the CE symbol <c>UE_GWorld</c>
    /// (enable = register, disable = unregister + free). Uses the mailbox
    /// (CMD_QUERY_PTR) because CE Lua's executeCodeEx can't read export returns.</summary>
    [RelayCommand]
    private Task GetGWorldAddressAsync()
        => PushOrCopyQueryScriptAsync(
            UE5DumpUI.Services.PointerQueryScriptGenerator.Target.GWorld);

    /// <summary>Add a stateful CE record that publishes the CE symbol
    /// <c>UE_GameEngine</c>. It prefers the <c>&amp;GEngine</c> SLOT (restart-stable, so
    /// the record auto-follows engine recreation exactly like <c>UE_GWorld</c>) and only
    /// falls back to an <c>allocateMemory</c> snapshot of the live <c>UEngine*</c> on
    /// games where no GEngine AOB validated. The choice is made at ENABLE time, not here
    /// — see <see cref="Services.PointerQueryScriptGenerator"/>. Uses the mailbox
    /// (CMD_QUERY_PTR).</summary>
    [RelayCommand]
    private Task GetGameEngineAddressAsync()
        => PushOrCopyQueryScriptAsync(
            UE5DumpUI.Services.PointerQueryScriptGenerator.Target.GameEngine);

    /// <summary>Deliver a global-pointer symbol record to Cheat Engine. Primary path:
    /// push it straight into CE via AOBMaker (<c>CreateAAScript</c>) so it lands as a
    /// real memory record. Fallback (AOBMaker not connected, or the push is refused):
    /// copy the paste-able CE memory-record XML to the clipboard — a bare AA body
    /// can't be pasted into a record, so it's wrapped as a <c>&lt;CheatEntry&gt;</c>
    /// via <see cref="Services.CheatTableBuilder.WrapAaScriptXml"/>. The record is a
    /// STATEFUL toggle: enabling registers the symbol, disabling frees it.</summary>
    private async Task PushOrCopyQueryScriptAsync(
        UE5DumpUI.Services.PointerQueryScriptGenerator.Target target)
    {
        try
        {
            ClearError();
            string sym = UE5DumpUI.Services.PointerQueryScriptGenerator.SymbolName(target);
            bool isEngine = target == UE5DumpUI.Services.PointerQueryScriptGenerator.Target.GameEngine;
            string desc = isEngine
                ? $"Get GameEngine → symbol {sym}"
                : $"Get GWorld → symbol {sym}";
            string script = UE5DumpUI.Services.PointerQueryScriptGenerator.Generate(target);

            // The record decides slot-vs-snapshot when it is ENABLED, so state the rule
            // rather than a result — claiming one here would be a guess about a later
            // session (and a silent downgrade to a frozen pointer is exactly the failure
            // the user would not notice).
            string backing = isEngine
                ? " It binds to the &GEngine slot when that AOB resolved (auto-follows a restart), " +
                  "otherwise to a UEngine* snapshot you re-tick to refresh."
                : "";

            // Do not push the SAME symbol twice. Both symbols this record registers are global,
            // so a second record shares them — and while its DISABLE is safe (it checks
            // ownership before freeing), a duplicate pair of records is still confusing and there
            // is no reason to create one. The plugin looks in the table when it can; for one that cannot,
            // the session's own memory answers, and a repeat click falls through to the clipboard instead of
            // being refused, because the legitimate reason to click again is "I deleted the record
            // and want it back", and pasting satisfies that without a second AOBMaker push.
            bool available = _aobMaker != null && await _aobMaker.CheckAvailabilityAsync();
            var add = available ? await CeAddOnce.StartAsync(_aobMaker!) : null;
            bool alreadyPushed = add?.CanSkip != true && _pushedQuerySymbols.Contains(sym);
            var pushed = add != null && !alreadyPushed ? await add.AddAsync(desc, script, CeGroupDll) : null;
            if (pushed?.Skipped == true)
            {
                StatusText = CeAddOnce.OneText(desc);
                _log.Info($"Teleport query-ptr: '{desc}' is already in CE's table, nothing added");
                return;
            }
            if (pushed?.Created == true)
            {
                _pushedQuerySymbols.Add(sym);
                StatusText = $"Added '{desc}' to Cheat Engine via AOBMaker — enable it in-game to " +
                             $"register the '{sym}' symbol, disable to free it." + backing;
                _log.Info($"Teleport query-ptr -> CE via AOBMaker: {desc}");
                return;
            }

            // No AOBMaker (or it refused) — fall back to the clipboard as paste-able CE XML.
            if (!await Helpers.ClipboardDelivery.TryAsync(_platform,
                    UE5DumpUI.Services.CheatTableBuilder.WrapAaScriptXml(desc, script)))
            {
                StatusText = Helpers.ClipboardDelivery.FailureText($"the CE record for '{desc}'");
                _log.Warn($"Teleport query-ptr: '{desc}' reached neither CE nor the clipboard");
                return;
            }
            StatusText = (alreadyPushed
                ? $"'{desc}' was already pushed to Cheat Engine this session — copied it as CE " +
                  "memory-record XML instead of adding a second record. "
                : available
                ? $"AOBMaker refused '{desc}' — copied it as CE memory-record XML instead. "
                : $"AOBMaker not connected — copied '{desc}' as CE memory-record XML to the clipboard. ")
                + $"Paste into Cheat Engine's address list (right-click → Paste), then enable it to register '{sym}'.";
            // [QUERYPTR-LOG-ABSENT-LABEL] Name the branch, the same three the status line tells apart. The
            // already-pushed branch comes first: AOBMaker was not asked for the record there, so neither "refused" nor
            // "absent" is what happened.
            string branch = alreadyPushed ? "already pushed this session"
                          : available ? "AOBMaker refused"
                          : "AOBMaker absent";
            _log.Info($"Teleport query-ptr -> clipboard XML ({branch}): {desc}");
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error("Teleport query-ptr failed", ex);
        }
    }

    /// <summary>Deliver a self-contained STATEFUL CE AA toggle script (God Mode /
    /// Keep Foreground: [ENABLE] = ON, [DISABLE] = OFF) the same way as the
    /// Global-Pointer records: push it straight into CE via AOBMaker
    /// (<c>CreateAAScript</c>) when the plugin is connected so it lands as a real
    /// memory record; otherwise fall back to the clipboard as paste-able CE
    /// memory-record XML — a bare AA body can't be pasted into a record, so it's
    /// wrapped as a <c>&lt;CheatEntry&gt;</c> via
    /// <see cref="Services.CheatTableBuilder.WrapAaScriptXml"/>.</summary>
    private async Task PushOrCopyToggleScriptAsync(string desc, string script)
    {
        try
        {
            ClearError();
            bool available = _aobMaker != null && await _aobMaker.CheckAvailabilityAsync();
            var pushed = available
                ? await (await CeAddOnce.StartAsync(_aobMaker!)).AddAsync(desc, script, CeGroupDll)
                : null;
            if (pushed?.Skipped == true)
            {
                StatusText = CeAddOnce.OneText(desc);
                _log.Info($"Teleport toggle-script: '{desc}' is already in CE's table, nothing added");
                return;
            }
            if (pushed?.Created == true)
            {
                StatusText = $"Added '{desc}' to Cheat Engine via AOBMaker — enable it in-game " +
                             "(tick = ON, untick = OFF).";
                _log.Info($"Teleport toggle-script -> CE via AOBMaker: {desc}");
                return;
            }

            // No AOBMaker (or it refused) — fall back to the clipboard as paste-able CE XML.
            if (!await Helpers.ClipboardDelivery.TryAsync(_platform,
                    UE5DumpUI.Services.CheatTableBuilder.WrapAaScriptXml(desc, script)))
            {
                StatusText = Helpers.ClipboardDelivery.FailureText($"the toggle script for '{desc}'");
                _log.Warn($"Teleport toggle-script: '{desc}' reached neither CE nor the clipboard");
                return;
            }
            StatusText = (available
                ? $"AOBMaker refused '{desc}' — copied it as CE memory-record XML instead. "
                : $"AOBMaker not connected — copied '{desc}' as CE memory-record XML to the clipboard. ")
                + "Paste into Cheat Engine's address list (right-click → Paste); tick = ON, untick = OFF.";
            _log.Info($"Teleport toggle-script -> clipboard XML (AOBMaker {(available ? "refused" : "absent")}): {desc}");
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error($"Teleport push/copy toggle-script '{desc}' failed", ex);
        }
    }

    // ── Move Speed multiplier (force MaxWalkSpeed, Laufen) ─────────────

    /// <summary>Tracks whether the move-speed override is held (so the global
    /// hotkey can toggle it).</summary>
    private bool _moveSpeedActive;

    /// <summary>[HELD-NO-PAWN-2026-12-29] A badge state beside 1 / 0 / negative: the DLL holds the value, and there is no
    /// pawn or world to write it to right now. The next one gets it, so the hold is on, and a toggle turns it off.</summary>
    private const int HeldPending = 2;
    private static readonly (string, string) HeldPendingBadge = ("ON (pending)", "#E0A050");   // as God Mode's

    /// <summary>Map the override state (1 = held, 0 = off, &lt;0 = no pawn / no
    /// CMC) onto the badge.</summary>
    private void ApplyMoveSpeedState(int state)
    {
        _moveSpeedActive = state is 1 or HeldPending;
        (MoveSpeedState, MoveSpeedBadgeColor) = state switch
        {
            HeldPending => HeldPendingBadge,
            1 => ("ON",          "#4EC9B0"),   // green — override held
            0 => ("OFF",         "#999999"),   // grey — base restored
            _ => ("Unavailable", "#C9A04E"),   // amber — no pawn / no CharacterMovement
        };
    }

    /// <summary>Format the live "Current: X (base Y)" readout from a knob.</summary>
    private void ApplyMoveSpeedReadout(MovementParams mp)
    {
        var k = mp.WalkSpeed;
        if ((!mp.HasCmc || !k.Resolved) && k.Active)
        {
            MoveSpeedCurrentText = Res.Format("str.TP.StHeldPending", k.Multiplier.ToString("0.###", CultureInfo.InvariantCulture));
            ApplyMoveSpeedState(HeldPending);
            return;
        }
        if (!mp.HasCmc || !k.Resolved)
        {
            MoveSpeedCurrentText = "Current: unavailable (no CharacterMovement on this pawn)";
            ApplyMoveSpeedState(-1);
            return;
        }
        MoveSpeedCurrentText = k.Active
            ? string.Format(CultureInfo.InvariantCulture,
                "Current: {0:0.#} cm/s  (base {1:0.#} × {2:0.##})", k.Current, k.Base, k.Multiplier)
            : string.Format(CultureInfo.InvariantCulture, "Current: {0:0.#} cm/s", k.Current);
        ApplyMoveSpeedState(k.Active ? 1 : 0);
    }

    /// <summary>↻ — re-read the live walk-speed value + override state.</summary>
    [RelayCommand]
    private async Task RefreshMoveSpeedAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var mp = await _dump.GetMovementParamsAsync();
            ApplyMoveSpeedReadout(mp);
            StatusText = mp.HasCmc
                ? "Read movement params."
                : "No CharacterMovement on the current pawn (enter gameplay, or this pawn is a vehicle / custom-movement type).";
        }
        catch (Exception ex)
        {
            ApplyMoveSpeedState(-1);
            SetError(ex);
            _log.Error("Teleport RefreshMoveSpeed failed", ex);
        }
        finally { IsBusy = false; }
    }

    private const string NoPawnText = "No pawn / no CharacterMovement — enter gameplay first.";

    /// <summary>What a negative state of a movement override or a time lever means. <paramref name="noTarget"/> is the
    /// sentence for the pawn or world not being there; the other states are something else, and one of them is a hold
    /// that stays on.</summary>
    private static string OverrideRefused(string what, int state, string noTarget) => state switch
    {
        Constants.OverrideHeldWriteFailedResult => Res.Format("str.TP.StOverrideHeldNotWritten", what),
        Constants.LaufenErrReflect              => Res.Format("str.TP.StOverrideUnreadable", what),
        Constants.OverrideNotReadyResult        => Res.Format("str.TP.StOverrideNotReady", what),
        _                                       => noTarget,
    };

    /// <summary>Apply the slider multiplier to MaxWalkSpeed and hold it via the
    /// DLL re-assert worker (base is captured DLL-side on first apply, so the
    /// multiplier never compounds and Reset restores the true original).</summary>
    [RelayCommand]
    private async Task ApplyMoveSpeedAsync()
    {
        if (!IsConnected) return;
        double mult = MoveSpeedMultiplier;
        try
        {
            IsBusy = true;
            ClearError();
            var r = await _dump.SetMovementMultiplierAsync("walk_speed", mult);
            // Refresh the live readout so the user sees the new held value.
            var mp = await _dump.GetMovementParamsAsync();
            ApplyMoveSpeedReadout(mp);
            StatusText = r.State switch
            {
                1   => string.Format(CultureInfo.InvariantCulture,
                         "✓ Walk speed held at {0:0}% ({1:0.#} cm/s). Drag + Apply to change; Reset to restore.",
                         mult * 100.0, mp.WalkSpeed.Current),
                // [W2-MS-PROMISE] With no pawn Laufen stores nothing, so nothing is queued to
                // "apply once a pawn exists" -- worded like its Gravity and Super Jump siblings.
                < 0 => OverrideRefused("Walk speed", r.State, NoPawnText),
                _   => "Walk speed override is off.",
            };
        }
        catch (Exception ex)
        {
            SetError(ex);
            StatusText = $"Apply walk speed failed: {ex.Message}";
            _log.Error("Teleport ApplyMoveSpeed failed", ex);
        }
        finally { IsBusy = false; }
    }

    /// <summary>Restore MaxWalkSpeed to its captured base and stop holding it.</summary>
    [RelayCommand]
    private async Task ResetMoveSpeedAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            await _dump.ResetMovementAsync("walk_speed");
            MoveSpeedExponent = 0.0;   // slider back to 100%
            var mp = await _dump.GetMovementParamsAsync();
            ApplyMoveSpeedReadout(mp);
            StatusText = "Walk speed restored to base.";
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error("Teleport ResetMoveSpeed failed", ex);
        }
        finally { IsBusy = false; }
    }

    /// <summary>Locate the MaxWalkSpeed field in GWorld — lands on the exact float
    /// on the CharacterMovement so the user can freeze / inspect it in the Live
    /// Walker (same handoff the per-vector pose locators use).</summary>
    [RelayCommand]
    private async Task LocateMoveSpeedInGWorldAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var mp = await _dump.GetMovementParamsAsync();
            ApplyMoveSpeedReadout(mp);
            var k = mp.WalkSpeed;
            if (!k.HasAddr)
            {
                StatusText = "No MaxWalkSpeed field to locate (this pawn has no CharacterMovement).";
                return;
            }
            StatusText = $"Locating {k.FieldName} {k.OwnerAddr}+0x{k.FieldOffset:X} in GWorld…";
            LocateValueInGWorld?.Invoke(k.OwnerAddr, k.FieldOffset, k.FieldName);
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error("Teleport LocateMoveSpeed failed", ex);
        }
        finally { IsBusy = false; }
    }

    // ── Time dilation (force TimeDilation / CustomTimeDilation, Hemmung) ─

    /// <summary>Map a lever's override state (1 = held, 0 = off, &lt;0 = no owner)
    /// onto its badge.</summary>
    private void ApplyLaneState(TimeLane lane, int state)
    {
        var (label, color) = state switch
        {
            HeldPending => HeldPendingBadge,
            1 => ("ON",          "#4EC9B0"),   // green — override held
            0 => ("OFF",         "#999999"),   // grey — natural value restored
            _ => ("Unavailable", "#C9A04E"),   // amber — no WorldSettings / no pawn
        };
        if (lane == TimeLane.Pawn) { PawnTimeState = label; PawnTimeBadgeColor = color; }
        else                        { WorldTimeState = label; WorldTimeBadgeColor = color; }
    }

    /// <summary>Fill BOTH lever readouts + badges from one get_time_state snapshot
    /// (the DLL holds world and pawn dilation independently and simultaneously).</summary>
    private void ApplyTimeDilationReadout(TimeState ts)
    {
        FillLaneReadout(TimeLane.World, ts.Global);
        FillLaneReadout(TimeLane.Pawn, ts.Pawn);
    }

    /// <summary>Format one lever's live "Current: X× (held; natural Y×)" readout and
    /// badge.</summary>
    private void FillLaneReadout(TimeLane lane, TimeDilationKnob k)
    {
        bool pawn = lane == TimeLane.Pawn;
        if (!k.Resolved && k.Active)
        {
            string held = Res.Format("str.TP.StHeldPending", k.Value.ToString("0.###", CultureInfo.InvariantCulture));
            if (pawn) PawnTimeCurrentText = held; else WorldTimeCurrentText = held;
            ApplyLaneState(lane, HeldPending);
            return;
        }
        if (!k.Resolved)
        {
            string txt = pawn
                ? "Current: unavailable (no player pawn — enter gameplay first)."
                : "Current: unavailable (no WorldSettings — enter a level first).";
            if (pawn) PawnTimeCurrentText = txt; else WorldTimeCurrentText = txt;
            ApplyLaneState(lane, -1);
            return;
        }
        string cur = k.Active
            ? string.Format(CultureInfo.InvariantCulture,
                "Current: {0:0.###}×  (held; natural {1:0.###}×)", k.Current, k.Base)
            : string.Format(CultureInfo.InvariantCulture, "Current: {0:0.###}×", k.Current);
        if (pawn) PawnTimeCurrentText = cur; else WorldTimeCurrentText = cur;
        ApplyLaneState(lane, k.Active ? 1 : 0);
    }

    /// <summary>↻ — re-read both levers' live dilation values + override state.</summary>
    [RelayCommand]
    private async Task RefreshTimeStateAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var ts = await _dump.GetTimeStateAsync();
            ApplyTimeDilationReadout(ts);
            StatusText = "Read time dilation.";
        }
        catch (Exception ex)
        {
            ApplyLaneState(TimeLane.World, -1);
            ApplyLaneState(TimeLane.Pawn, -1);
            SetError(ex);
            _log.Error("Teleport RefreshTimeState failed", ex);
        }
        finally { IsBusy = false; }
    }

    /// <summary>Quiet read-back of both held levers (used on connect): the DLL's
    /// re-assert worker keeps holding each dilation until a reset or the DLL's
    /// shutdown, so on a UI reconnect the card should reflect whatever is engaged (a
    /// value set by a prior session or a CE .CT record) — the same "state lives in
    /// the DLL" model as teleport markers. Syncs each slider to its engaged value so
    /// the card shows the true override; leaves a slider at the persisted preference
    /// when that lever isn't held. Does not touch StatusText.</summary>
    private async Task RefreshHeldTimeStateAsync()
    {
        if (!IsConnected) return;
        try
        {
            var ts = await _dump.GetTimeStateAsync();
            ApplyTimeDilationReadout(ts);
            if (ts.Global.Active) WorldTimeDilation = ts.Global.Value; // reflect engaged value
            if (ts.Pawn.Active)   PawnTimeDilation   = ts.Pawn.Value;
        }
        catch (Exception ex)
        {
            ApplyLaneState(TimeLane.World, -1);
            ApplyLaneState(TimeLane.Pawn, -1);
            _log.Error("Teleport RefreshHeldTimeState failed", ex);
        }
    }


    /// <summary>The in-flight connect prime, so a test can await it instead of racing it.</summary>
    /// <remarks>⚠ NOT just a convenience. The prime is fire-and-forget by design (a
    /// reconnect must not block the UI thread on eight pipe round-trips), which makes any
    /// assertion that COUNTS calls non-deterministic: `RefreshCursor_reads_live_state`
    /// asserts one <c>GetMouseCursorAsync</c> and would see one or two depending on whether
    /// the background prime had landed yet. Weakening that assertion to ">= 1" would hide
    /// exactly the kind of duplicate-call regression it exists to catch, so the seam is the
    /// honest fix. The UI thread never waits on it: what awaits it in production is the
    /// experimental teardown, itself fire-and-forget, which must act on what the prime read.</remarks>
    internal Task ConnectPrime { get; private set; } = Task.CompletedTask;

    /// <summary>
    /// Quiet read-back of EVERY badge the disconnect branch resets, run once on connect.
    /// </summary>
    /// <remarks>
    /// <para>⛔ WHY THIS EXISTS. <see cref="SetConnected"/>'s disconnect branch walks its
    /// badges back to Unknown, and a badge the connect branch does not prime sits at
    /// "Unknown" while the DLL holds a definite answer for it. [BADGEPRIME].</para>
    ///
    /// <para>It is not cosmetic: a DLL hold SURVIVES a UI reconnect, until the DLL itself
    /// shuts down (that is the whole premise of <c>RefreshHeldProtectStateAsync</c>). So after
    /// a UI restart an unprimed but still-active Fly, Move Speed or Gravity
    /// hold would show "Unknown", and the user would have no sign the game was still
    /// modified.</para>
    ///
    /// <para>⚠ QUIET IS THE WHOLE CONTRACT. The button-driven <c>Refresh*Async</c> methods
    /// set <c>IsBusy</c> — which flickers every <c>CanOperate</c>-bound control — and write
    /// <c>StatusText</c>, which would stamp over the "Connected" that <see cref="SetConnected"/>
    /// has just set. That is why they are not simply called here, and why each read below
    /// applies its readout and logs on failure without touching either.</para>
    ///
    /// <para>Sequential on purpose: twelve badges need only eight pipe round-trips (four
    /// cards share <c>GetMovementParamsAsync</c>), and firing them one after another keeps
    /// a reconnect from bursting the pipe. One failure must not skip the rest, so every
    /// read is guarded on its own.</para>
    ///
    /// <para>⛔ ADDING A CARD? Add its reset to <see cref="SetConnected"/> AND its prime
    /// here. The two lists are kept honest by <c>tools/check_badge_prime_symmetry.py</c>,
    /// which fails if a badge is reset on disconnect and primed by nothing on connect.</para>
    /// </remarks>
    private async Task PrimeHeldBadgesAsync()
    {
        // God Mode, and the two time lanes.
        await PrimeOneAsync(RefreshHeldProtectStateAsync, "protect");
        await PrimeOneAsync(RefreshHeldTimeStateAsync, "time");

        // Four cards off ONE call: Move Speed, Gravity, Super Jump, Gravity Direction.
        await PrimeOneAsync(async () =>
        {
            var mp = await _dump.GetMovementParamsAsync();
            ApplyMoveSpeedReadout(mp);
            ApplyGravityReadout(mp);
            ApplySuperJumpReadout(mp);
            ApplyGravDirReadout(mp);
        }, "movement");

        await PrimeOneAsync(async () =>
            ApplyDebugCameraState(await _dump.GetDebugCameraStateAsync()), "debugcamera");
        await PrimeOneAsync(async () =>
            ApplyForegroundLockState(await _dump.GetForegroundLockAsync()), "foreground");
        await PrimeOneAsync(async () =>
        {
            var fly = await _dump.FlyGetStateAsync();
            TakeHeldFly(fly);
            ApplyFlyReadout(fly);
        }, "fly");
        await PrimeOneAsync(async () =>
        {
            var seeThrough = await _dump.SeeThroughGetStateAsync();
            TakeHeldSeeThrough(seeThrough);
            ApplySeeThroughReadout(seeThrough);
        }, "seethrough");
        await PrimeOneAsync(async () =>
            ApplyMouseCursorState(await _dump.GetMouseCursorAsync()), "cursor");
        // [A4-STEALTH-PRIME] The Stealth hold survives a UI reconnect like every other hold.
        await PrimeOneAsync(RefreshHeldStealthStateAsync, "stealth");

        // Not a badge, but read on connect for the same reason: without it PoseMap stays "" until the
        // user presses Refresh -- and the library's map flags and "Add from fields" both work off it.
        // RefreshCurrentMapAsync is already quiet (no IsBusy, no StatusText). [W2-TPREL-MAP]
        await PrimeOneAsync(RefreshCurrentMapAsync, "pose");
    }

    /// <summary>One quiet prime: log-only on failure, and never abandons the rest.</summary>
    /// <remarks>Leaving the badge at Unknown IS the honest outcome for a read that failed,
    /// so the catch deliberately does not force any other state; the log is what tells a
    /// prime that threw from a badge that is genuinely Unknown.</remarks>
    private async Task PrimeOneAsync(Func<Task> read, string what)
    {
        if (!IsConnected) return;
        try
        {
            await read();
        }
        catch (Exception ex)
        {
            _log.Error($"Teleport prime '{what}' failed — its badge stays Unknown", ex);
        }
    }
    /// <summary>[A4-STEALTH-PRIME] Quiet read-back of the Stealth hold (used on connect). The DLL has no "stealth"
    /// record: the hold is a numeric force_field at 0, so it is recognised by intersecting the meter's candidates
    /// (find_stealth_meter) with the DLL's live forced fields (get_forced_fields). ⛔ Never "any numeric job at 0": that
    /// may be a Property Search Force, and the experimental gate-off would then release it. Nothing forced at all is a
    /// definite Off; a forced field that is not a meter candidate leaves the honest Unknown.</summary>
    private async Task RefreshHeldStealthStateAsync()
    {
        if (!IsConnected) return;
        var forced = await _dump.GetForcedFieldsAsync();
        _stealthNoneHeld = forced.Count == 0;
        if (forced.Count == 0)
        {
            _stealthArmed = false;
            _stealthKnown = true;
            ApplyStealthState(0);
            return;
        }
        var cands = await _dump.FindStealthMeterAsync();
        // [EXPOFF-ROUND3-PAUSED] Read, whatever the match: a hold it cannot match to a meter may be a Property Search
        // Force, which no teardown may release, so leaving it to that panel's strip is the answer, not a gap.
        _stealthKnown = true;
        UE5DumpUI.Models.StealthCandidate? held = null;
        foreach (var c in cands)
        {
            foreach (var f in forced)
            {
                if (f.Kind == "numeric" && f.Value == 0 && f.ClassName == c.ClassName && f.FieldName == c.FieldName)
                {
                    held = c;
                    break;
                }
            }
            if (held != null) break;
        }
        // Unmatched, the hold is left as the card knew it: a disconnect has already cleared the card's claim, and the
        // main window's second prime of one connect must not drop a hold made between the two.
        if (held == null) { ApplyStealthState(-1); return; }
        _stealthCandidate = held;
        _stealthArmed = true;
        StealthFieldText = $"{held.ClassName}::{held.FieldName} = 0 (held)";
        ApplyStealthState(1);
    }

    /// <summary>Quiet read-back of the God Mode hold (used on connect). The DLL's
    /// re-assert worker keeps driving <c>want</c> until an OFF or the DLL's
    /// shutdown, so a UI reconnect should show the badge that is actually in force
    /// rather than "Unknown" until the user presses ↻. Log-only on failure, and it
    /// never touches IsBusy or StatusText — see the call site for why.</summary>
    private async Task RefreshHeldProtectStateAsync()
    {
        if (!IsConnected) return;
        try
        {
            ApplyProtectState(await _dump.GetProtectStateAsync());
        }
        catch (Exception ex)
        {
            ApplyGodModeState(-1);
            _log.Error("Teleport RefreshHeldProtectState failed", ex);
        }
    }

    /// <summary>Hold one lever at its slider's absolute value via the DLL re-assert
    /// worker (the natural value is captured DLL-side, so Reset restores the true
    /// original even if the game changed dilation meanwhile). World and pawn are
    /// independent — applying one never disturbs the other.</summary>
    private async Task ApplyTimeAsync(TimeLane lane)
    {
        if (!IsConnected) return;
        double value = lane == TimeLane.Pawn ? PawnTimeDilation : WorldTimeDilation;
        string scope = LaneName(lane);
        try
        {
            IsBusy = true;
            ClearError();
            var r = await _dump.SetTimeDilationAsync(LaneKey(lane), value);
            var ts = await _dump.GetTimeStateAsync();
            ApplyTimeDilationReadout(ts);
            StatusText = r.State switch
            {
                1   => string.Format(CultureInfo.InvariantCulture,
                         "✓ {0} time held at {1:0.###}× ({2:0}%). Drag + Apply to change; Reset to restore.",
                         scope, value, value * 100.0),
                // [W2-MS-PROMISE] twin: Hemmung::SetDilation returns before storing anything when the
                // owner does not resolve, so nothing is queued to "apply once" it exists either.
                < 0 => OverrideRefused($"{scope} time", r.State, lane == TimeLane.Pawn
                         ? "No player pawn — enter gameplay first."
                         : "No WorldSettings — enter a level first."),
                _   => $"{scope} time override is off.",
            };
        }
        catch (Exception ex)
        {
            SetError(ex);
            StatusText = $"Apply {scope.ToLowerInvariant()} time dilation failed: {ex.Message}";
            _log.Error($"Teleport Apply {scope} time failed", ex);
        }
        finally { IsBusy = false; }
    }

    /// <summary>Restore one lever to its captured natural value and stop holding it;
    /// the other lever keeps its state.</summary>
    private async Task ResetTimeAsync(TimeLane lane)
    {
        if (!IsConnected) return;
        string scope = LaneName(lane);
        try
        {
            IsBusy = true;
            ClearError();
            await _dump.ResetTimeDilationAsync(LaneKey(lane));
            if (lane == TimeLane.Pawn) PawnTimeDilation = 1.0; else WorldTimeDilation = 1.0;
            var ts = await _dump.GetTimeStateAsync();
            ApplyTimeDilationReadout(ts);
            StatusText = scope + " time restored to normal.";
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error($"Teleport Reset {scope} time failed", ex);
        }
        finally { IsBusy = false; }
    }

    /// <summary>Preset buttons (Freeze / ½× / Normal / 2× …): set the lever's slider
    /// to the parameter value, then Apply. The parameter is an invariant-culture
    /// double string (e.g. "0.5").</summary>
    private async Task ApplyTimePresetAsync(TimeLane lane, string value)
    {
        if (!double.TryParse(value, NumberStyles.Float, CultureInfo.InvariantCulture, out double v))
            return;
        double clamped = Math.Clamp(v, 0.0, 3.0);
        if (lane == TimeLane.Pawn) PawnTimeDilation = clamped; else WorldTimeDilation = clamped;
        await ApplyTimeAsync(lane);
    }

    // Per-lever command wrappers (CommunityToolkit generates XxxCommand for each).
    [RelayCommand] private Task ApplyWorldTimeAsync() => ApplyTimeAsync(TimeLane.World);
    [RelayCommand] private Task ResetWorldTimeAsync() => ResetTimeAsync(TimeLane.World);
    [RelayCommand] private Task ApplyWorldTimePresetAsync(string value) => ApplyTimePresetAsync(TimeLane.World, value);
    [RelayCommand] private Task ApplyPawnTimeAsync() => ApplyTimeAsync(TimeLane.Pawn);
    [RelayCommand] private Task ResetPawnTimeAsync() => ResetTimeAsync(TimeLane.Pawn);
    [RelayCommand] private Task ApplyPawnTimePresetAsync(string value) => ApplyTimePresetAsync(TimeLane.Pawn, value);

    // ── Gravity multiplier (force GravityScale, Laufen) ────────────────

    /// <summary>Tracks whether the gravity override is held (hotkey toggle).</summary>
    private bool _gravityActive;

    private void ApplyGravityState(int state)
    {
        _gravityActive = state is 1 or HeldPending;
        (GravityState, GravityBadgeColor) = state switch
        {
            HeldPending => HeldPendingBadge,
            1 => ("ON",          "#4EC9B0"),
            0 => ("OFF",         "#999999"),
            _ => ("Unavailable", "#C9A04E"),
        };
    }

    private void ApplyGravityReadout(MovementParams mp)
    {
        var k = mp.Gravity;
        if ((!mp.HasCmc || !k.Resolved) && k.Active)
        {
            GravityCurrentText = Res.Format("str.TP.StHeldPending", k.Multiplier.ToString("0.###", CultureInfo.InvariantCulture));
            ApplyGravityState(HeldPending);
            return;
        }
        if (!mp.HasCmc || !k.Resolved)
        {
            GravityCurrentText = "Current: unavailable (no CharacterMovement on this pawn)";
            ApplyGravityState(-1);
            return;
        }
        GravityCurrentText = k.Active
            ? string.Format(CultureInfo.InvariantCulture,
                "Current: {0:0.###}×  (base {1:0.###} × {2:0.##})", k.Current, k.Base, k.Multiplier)
            : string.Format(CultureInfo.InvariantCulture, "Current: {0:0.###}× GravityScale", k.Current);
        ApplyGravityState(k.Active ? 1 : 0);
    }

    /// <summary>↻ — re-read the live GravityScale + override state.</summary>
    [RelayCommand]
    private async Task RefreshGravityAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var mp = await _dump.GetMovementParamsAsync();
            ApplyGravityReadout(mp);
            StatusText = mp.HasCmc ? "Read movement params."
                : "No CharacterMovement on the current pawn.";
        }
        catch (Exception ex)
        {
            ApplyGravityState(-1);
            SetError(ex);
            _log.Error("Teleport RefreshGravity failed", ex);
        }
        finally { IsBusy = false; }
    }

    /// <summary>Apply the slider multiplier to GravityScale and hold it.</summary>
    [RelayCommand]
    private async Task ApplyGravityAsync()
    {
        if (!IsConnected) return;
        double mult = GravityMultiplier;
        try
        {
            IsBusy = true;
            ClearError();
            var r = await _dump.SetMovementMultiplierAsync("gravity", mult);
            var mp = await _dump.GetMovementParamsAsync();
            ApplyGravityReadout(mp);
            StatusText = r.State switch
            {
                1   => string.Format(CultureInfo.InvariantCulture,
                         "✓ Gravity held at {0:0}% ({1:0.###}× GravityScale).", mult * 100.0, mp.Gravity.Current),
                < 0 => OverrideRefused("Gravity", r.State, NoPawnText),
                _   => "Gravity override is off.",
            };
        }
        catch (Exception ex)
        {
            SetError(ex);
            StatusText = $"Apply gravity failed: {ex.Message}";
            _log.Error("Teleport ApplyGravity failed", ex);
        }
        finally { IsBusy = false; }
    }

    /// <summary>Restore GravityScale to its captured base.</summary>
    [RelayCommand]
    private async Task ResetGravityAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            await _dump.ResetMovementAsync("gravity");
            GravityExponent = 0.0;
            var mp = await _dump.GetMovementParamsAsync();
            ApplyGravityReadout(mp);
            StatusText = "Gravity restored to base.";
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error("Teleport ResetGravity failed", ex);
        }
        finally { IsBusy = false; }
    }

    /// <summary>Locate the GravityScale field in GWorld.</summary>
    [RelayCommand]
    private async Task LocateGravityInGWorldAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var mp = await _dump.GetMovementParamsAsync();
            ApplyGravityReadout(mp);
            var k = mp.Gravity;
            if (!k.HasAddr)
            {
                StatusText = "No GravityScale field to locate (this pawn has no CharacterMovement).";
                return;
            }
            StatusText = $"Locating {k.FieldName} {k.OwnerAddr}+0x{k.FieldOffset:X} in GWorld…";
            LocateValueInGWorld?.Invoke(k.OwnerAddr, k.FieldOffset, k.FieldName);
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error("Teleport LocateGravity failed", ex);
        }
        finally { IsBusy = false; }
    }

    // ── Fly (Dunste — no-gravity keyboard-driven 3D flight) ────────────

    private void ApplyFlyState(int state)
    {
        _flyActive = state == 1;
        _flyKnown = state >= 0;   // -1 is a failure or a disconnect, unless ApplyFlyReadout's no-pawn reply sets it
        (FlyState, FlyBadgeColor) = state switch
        {
            1 => ("ON",          "#4EC9B0"),
            0 => ("OFF",         "#999999"),
            _ => ("Unavailable", "#C9A04E"),
        };
    }

    private void ApplyFlyReadout(FlyStatus st)
    {
        if (!st.HasCmc)
        {
            FlyCurrentText = $"Current: unavailable ({Helpers.FlyText.WhyNot(st.Code)})";
            ApplyFlyState(-1);
            // Dunste answers `active` whatever the pawn, and its worker flies the next pawn: the flight is not over.
            _flyActive = st.Active;
            _flyKnown = true;
            return;
        }
        // [FLY-REPORTS-WISH] With the collision the DLL read on the pawn, not the one the checkbox asked for.
        FlyCurrentText = st.Active
            ? string.Format(CultureInfo.InvariantCulture,
                "Flying at {0:0} uu/s (MovementMode = {1}{2}).", st.Speed, st.CurrentMode,
                Helpers.FlyText.CollisionClause(st.Collision)) + FlyKeysClause(st.Preset)
            : st.CurrentMode == Helpers.FlyText.MoveFlying ? Helpers.FlyText.AlreadyFlying(st.CurrentMode, st.Collision)
            : string.Format(CultureInfo.InvariantCulture,
                "Ready (MovementMode = {0}{1}). Toggle Fly ON to take off.", st.CurrentMode,
                Helpers.FlyText.CollisionClause(st.Collision));
        ApplyFlyState(st.Active ? 1 : 0);
    }

    /// <summary>[FLY-CARD-IN-FORCE-2027-01-01] The keys Fly runs with, when the card shows others: another client chose them.
    /// </summary>
    private string FlyKeysClause(int preset)
        => preset == FlyPresetIndex || preset < 0 || preset >= FlyPresets.Count ? ""
            : " " + Helpers.AobMakerStatus.Say("str.TP.FlyKeysInForce", "Keys: {0}.", FlyPresets[preset]);

    /// <summary>[FLY-CARD-IN-FORCE-2027-01-01] True while the cards' controls take what the DLL already runs with, which must
    /// not be sent back to it.</summary>
    private bool _takingHeldValues;

    /// <summary>A Fly that outlived the last UI: its controls show what it runs with. Off, they keep what the user set
    /// for the next one.</summary>
    private void TakeHeldFly(FlyStatus st)
    {
        if (!st.Active) return;
        _takingHeldValues = true;
        try
        {
            if (st.Preset >= 0 && st.Preset < FlyPresets.Count) FlyPresetIndex = st.Preset;
            if (st.Speed > 0) FlySpeed = st.Speed;
            FlyNoclip = st.Noclip;
        }
        finally { _takingHeldValues = false; }
    }

    private void TakeHeldSeeThrough(SeeThroughStatus st)
    {
        if (!st.Active) return;
        _takingHeldValues = true;
        try { SeeThroughPierce = st.PierceCount; }
        finally { _takingHeldValues = false; }
    }

    /// <summary>[FLY-REPORTS-WISH] The step between re-reads while the observed collision catches up.</summary>
    internal TimeSpan FlySettleStep { get; set; } = TimeSpan.FromMilliseconds(100);

    /// <summary>How many steps the card waits at most: about a second at the default step.</summary>
    private const int FlySettleSteps = 10;

    /// <summary>
    /// [FLY-REPORTS-WISH] A reply to the request that changes noclip is read before the Fly worker's next tick applies
    /// it on the game thread, so its collision is the one from before. Re-read while Fly is on and the reading
    /// disagrees with the request; what is left after the window is what the card reports.
    /// </summary>
    private async Task<FlyStatus> SettleFlyCollisionAsync(FlyStatus st, bool noclipAsked)
    {
        for (int i = 0; i < FlySettleSteps && st.Active && !Helpers.FlyText.CollisionAgrees(noclipAsked, st.Collision); i++)
        {
            await Task.Delay(FlySettleStep);
            st = await _dump.FlyGetStateAsync();
        }
        return st;
    }

    /// <summary>Enable Fly: force MOVE_Flying and start the DLL worker (keyboard
    /// input is read DLL-side). Pushes the current speed + preset too.</summary>
    [RelayCommand]
    private async Task ApplyFlyAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var st = await _dump.FlySetAsync(enable: true, speed: FlySpeed, preset: FlyPresetIndex, noclip: FlyNoclip);
            // Whether it engaged is the enable reply's; the collision is read once the worker has had its tick.
            var seen = await SettleFlyCollisionAsync(st, FlyNoclip);
            ApplyFlyReadout(seen);
            // ⛔ REPORT THE EFFECT, NOT THE ATTEMPT. HasCmc says a CharacterMovement was
            // RESOLVED — it says nothing about whether the MovementMode write landed, and
            // that write is the only reason the pawn flies. The DLL leaves Active false
            // and returns FR_ERR_WRITE when it did not, and FlyStatus.State carries the code.
            StatusText = !st.HasCmc
                ? $"Fly could not engage ({Helpers.FlyText.WhyNot(st.Code)})."
                : st.Active
                    ? $"✈ Fly ON ({Helpers.FlyText.ModeWord(FlyNoclip, seen.Collision)}) — {FlyPresets[Math.Clamp(FlyPresetIndex, 0, FlyPresets.Count - 1)]}."
                    : $"Fly did NOT engage (code {st.State}) — the pawn is still in MovementMode {st.CurrentMode}.";
        }
        catch (Exception ex)
        {
            ApplyFlyState(-1);
            SetError(ex);
            _log.Error("Teleport ApplyFly failed", ex);
        }
        finally { IsBusy = false; }
    }

    /// <summary>Disable Fly: restore the captured MovementMode + stop the worker.</summary>
    [RelayCommand]
    private Task ResetFlyAsync() => TurnFlyOffAsync();

    /// <returns>Whether the DLL answered that its worker stopped, which a teardown needs of every OFF it sends before
    /// it pays its debt. A MovementMode it could not restore does not count against it: sent again, the OFF finds an
    /// idle worker and restores nothing more.</returns>
    private async Task<bool> TurnFlyOffAsync()
    {
        if (!IsConnected) return false;
        try
        {
            IsBusy = true;
            ClearError();
            var st = await _dump.FlySetAsync(enable: false, speed: null, preset: null, noclip: null);
            ApplyFlyReadout(st);
            // ⛔ The same rule on the way back down, and this is the worse half: the DLL
            // returns FR_ERR_WRITE when the worker stopped but the captured MovementMode was
            // NOT restored — the feature reads OFF over a pawn that is still flying, which is
            // the [FREEZESTUCK-2026-08-18] shape, so "Fly OFF." is said only when it holds.
            StatusText = st.State < 0
                ? $"Fly stopped, but the MovementMode was NOT restored (code {st.State}) — the pawn may still be flying (MovementMode {st.CurrentMode})."
                : "Fly OFF.";
            return !st.Active;
        }
        catch (Exception ex)
        {
            ApplyFlyState(-1);
            SetError(ex);
            _log.Error("Teleport ResetFly failed", ex);
            return false;
        }
        finally { IsBusy = false; }
    }

    /// <summary>↻ — re-read the live fly state from the current pawn.</summary>
    [RelayCommand]
    private async Task RefreshFlyAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var st = await _dump.FlyGetStateAsync();
            ApplyFlyReadout(st);
            StatusText = st.HasCmc ? "Read fly state."
                : Helpers.FlyText.WhyNotLine(st.Code);
        }
        catch (Exception ex)
        {
            ApplyFlyState(-1);
            SetError(ex);
            _log.Error("Teleport RefreshFly failed", ex);
        }
        finally { IsBusy = false; }
    }

    /// <summary>Live speed change: push to the DLL only while fly is active
    /// (otherwise it takes effect on the next enable).</summary>
    partial void OnFlySpeedChanged(double value)
    {
        if (_flyActive && IsConnected && !_takingHeldValues)
            _ = PushFlyConfigAsync(speed: value, preset: null, noclip: null);
    }

    /// <summary>Live preset change: push to the DLL (takes effect next tick).</summary>
    partial void OnFlyPresetIndexChanged(int value)
    {
        if (IsConnected && !_takingHeldValues)
            _ = PushFlyConfigAsync(speed: null, preset: value, noclip: null);
    }

    /// <summary>Live noclip toggle: push to the DLL (takes effect next tick).</summary>
    partial void OnFlyNoclipChanged(bool value)
    {
        if (IsConnected && !_takingHeldValues)
            _ = PushFlyConfigAsync(speed: null, preset: null, noclip: value);
    }

    /// <summary>Push a config-only change (no enable field) and refresh the badge.</summary>
    private async Task PushFlyConfigAsync(double? speed, int? preset, bool? noclip)
    {
        try
        {
            var st = await _dump.FlySetAsync(enable: null, speed: speed, preset: preset, noclip: noclip);
            if (noclip is bool asked) st = await SettleFlyCollisionAsync(st, asked);   // the worker applies it next tick
            ApplyFlyReadout(st);
        }
        catch (Exception ex)
        {
            _log.Error("Teleport PushFlyConfig failed", ex);
        }
    }

    // ── See-through occluders (Schlacht) ───────────────────────────────

    private void ApplySeeThroughState(int state)
    {
        _seeThroughActive = state == 1;
        _seeThroughKnown = state >= 0;   // -1 is a failure or a disconnect
        (SeeThroughState, SeeThroughBadgeColor) = state switch
        {
            1 => ("ON",          "#4EC9B0"),
            0 => ("OFF",         "#999999"),
            _ => ("Unavailable", "#C9A04E"),
        };
    }

    /// <summary>Schlacht::STR_ERR_NO_HOOK — the DLL refused to enable because the
    /// game-thread ProcessEvent hook is down, so the ~10 Hz tracing invokes would
    /// have had to run off the game thread.</summary>
    private const int SeeThroughNoHookCode = -5;

    /// <summary>Schlacht::STR_ERR_REFLECTION — refused at enable: this build lacks LineTraceSingle or
    /// SetActorHiddenInGame, so nothing could ever be hidden. [P1-SEETHRU-NOPRODUCER]</summary>
    private const int SeeThroughReflectionCode = -3;

    private void ApplySeeThroughReadout(SeeThroughStatus st)
    {
        ApplySeeThroughState(st.Active ? 1 : 0);

        // The refusal is the one state the user must be told about explicitly:
        // nothing visibly happens, so without this the feature just looks broken.
        // It is also RECOVERABLE — the hook install can fail on one attempt and
        // succeed on the next — so the message says to try again rather than
        // declaring the game unsupported.
        // Gate on the REFUSAL code, not on HookActive alone: the hook installs
        // lazily, so `hook_active == false` is the normal state of a fresh session
        // that has not invoked anything yet. HookActive only decides whether the
        // refusal still stands — once it recovers, this falls through to plain OFF,
        // which is the "restored" signal.
        if (!st.Active && st.Code == SeeThroughNoHookCode && !st.HookActive)
        {
            SeeThroughState = "Unavailable";
            SeeThroughBadgeColor = "#C9A04E";
            SeeThroughCurrentText =
                "Game-thread hook unavailable — See-through needs it to trace the view, "
                + "and running those calls off the game thread is unsafe. This can be a "
                + "temporary failure; press Apply again to retry.";
            return;
        }

        // [P1-SEETHRU-NOPRODUCER] Refused at enable because the build cannot hide anything. Unlike the hook refusal
        // above this is a property of the build, so it offers no retry.
        if (!st.Active && st.Code == SeeThroughReflectionCode)
        {
            SeeThroughState = "Unavailable";
            SeeThroughBadgeColor = "#C9A04E";
            SeeThroughCurrentText =
                "Not supported on this game build — LineTraceSingle or SetActorHiddenInGame is missing "
                + "(cooked out), so See-through cannot hide anything.";
            return;
        }

        // Leftover-hidden: must be tested BEFORE the plain-off early-return below,
        // and kept on the card rather than only in the one-shot status line.
        if (!st.Active && st.HiddenCount > 0)
        {
            // [P1-SEETHRU-GIVEUP] ...but "they reappear" only while the DLL is still waiting. After the restore window
            // it gives up, and the card now carries the log's remedy instead of a promise nothing keeps.
            SeeThroughCurrentText = st.RestoreAbandoned
                ? $"Off — {st.HiddenCount} actor(s) still hidden: the game thread stayed paused past the restore "
                  + "window, so the automatic restore gave up. Turn See-through on and off again with the game "
                  + "running to restore them."
                : $"Off — {st.HiddenCount} actor(s) still hidden (the game thread was paused). "
                  + "Click back into the game and they reappear; Keep Foreground avoids this.";
            return;
        }

        if (!st.Active)
        {
            SeeThroughCurrentText = "—";
            return;
        }

        SeeThroughCurrentText = st.HasTarget
            ? (st.HiddenCount > 0
                ? "Active — hiding the occluder in front of your character."
                : "Active — nothing blocking the view right now.")
            : "Active — waiting for a pawn/camera (menu / loading?).";
        if (st.PierceCount != SeeThroughPierce)   // [FLY-CARD-IN-FORCE-2027-01-01] another client chose the depth
            SeeThroughCurrentText += " " + Helpers.AobMakerStatus.Say("str.TP.SeeThroughDepthInForce", "Running at pierce depth {0}.",
                st.PierceCount);
    }

    [RelayCommand]
    private async Task ApplySeeThroughAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true; ClearError();
            var st = await _dump.SeeThroughSetAsync(enable: true, count: SeeThroughPierce);
            ApplySeeThroughReadout(st);
            StatusText = st.Active
                ? $"See-through ON — hiding the nearest {SeeThroughPierce} occluder(s) in the view."
                : st.Code == SeeThroughNoHookCode
                    ? "See-through refused: the game-thread hook is not available. "
                      + "Press Apply again to retry — this failure is often transient."
                    : st.Code == SeeThroughReflectionCode
                        ? "See-through refused: this game build cannot hide actors "
                          + "(LineTraceSingle / SetActorHiddenInGame is missing)."
                        : "See-through could not be enabled.";
        }
        catch (Exception ex) { ApplySeeThroughState(-1); SetError(ex); _log.Error("Teleport ApplySeeThrough failed", ex); }
        finally { IsBusy = false; }
    }

    [RelayCommand]
    private Task ResetSeeThroughAsync() => TurnSeeThroughOffAsync();

    /// <returns>Whether the DLL answered that See-through is off, which a teardown needs of every OFF it sends before
    /// it pays its debt. Actors a paused game thread could not un-hide yet do not count against it: Schlacht keeps
    /// their record and restores them once the game thread runs.</returns>
    private async Task<bool> TurnSeeThroughOffAsync()
    {
        if (!IsConnected) return false;
        try
        {
            IsBusy = true; ClearError();
            var st = await _dump.SeeThroughSetAsync(enable: false, count: null);
            ApplySeeThroughReadout(st);
            // A disable while the game thread is paused/backgrounded CANNOT un-hide:
            // the DLL keeps the record (so a later enable restores it) and reports the
            // leftover in HiddenCount. Clicking in the UI backgrounds the game, which
            // is exactly when this fires, so saying only "OFF" would
            // leave an actor invisible in the game with no hint why.
            StatusText = st.HiddenCount > 0
                ? $"See-through OFF — {st.HiddenCount} actor(s) are still hidden because the game "
                  + "thread is paused (game in the background?). They are restored automatically as "
                  + "soon as you click back into the game. Keep Foreground prevents this."
                : "See-through OFF.";
            return !st.Active;
        }
        catch (Exception ex)
        {
            ApplySeeThroughState(-1);
            SetError(ex);
            _log.Error("Teleport ResetSeeThrough failed", ex);
            return false;
        }
        finally { IsBusy = false; }
    }

    /// <summary>Live pierce-depth change: push to the DLL only while active (else it
    /// takes effect on the next See-through ON).</summary>
    partial void OnSeeThroughPierceChanged(int value)
    {
        OnPropertyChanged(nameof(SeeThroughPierceValue));
        if (_seeThroughActive && IsConnected && !_takingHeldValues)
            _ = PushSeeThroughPierceAsync(value);
    }

    private async Task PushSeeThroughPierceAsync(int count)
    {
        try { var st = await _dump.SeeThroughSetAsync(enable: null, count: count); ApplySeeThroughReadout(st); }
        catch (Exception ex) { _log.Error("Teleport PushSeeThroughPierce failed", ex); }
    }

    [RelayCommand]
    private async Task RefreshSeeThroughAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true; ClearError();
            var st = await _dump.SeeThroughGetStateAsync();
            ApplySeeThroughReadout(st);
        }
        catch (Exception ex) { ApplySeeThroughState(-1); SetError(ex); _log.Error("Teleport RefreshSeeThrough failed", ex); }
        finally { IsBusy = false; }
    }

    /// <summary>Push a self-contained CE AA toggle script (tick = ON, untick = OFF)
    /// that drives See-through through the DLL mailbox (CMD_SEETHROUGH) straight into
    /// CE via AOBMaker. AOBMaker ONLY — no clipboard fallback (by request); the button
    /// is disabled (grayed out) when the AOBMaker plugin isn't detected, so this
    /// command is only reachable when a push can actually happen.</summary>
    [RelayCommand]
    private async Task AddSeeThroughToCeAsync()
    {
        if (_aobMaker == null || !IsAobMakerAvailable) return;   // defence in depth; button is grayed out
        try
        {
            ClearError();
            const string desc = "See-through occluders (toggle)";
            var pushed = await (await CeAddOnce.StartAsync(_aobMaker)).AddAsync(
                desc, UE5DumpUI.Services.SeeThroughScriptGenerator.Generate(), CeGroupDll);
            StatusText = pushed.Skipped
                ? CeAddOnce.OneText(desc)
                : pushed.Created
                ? $"Added '{desc}' to Cheat Engine via AOBMaker — enable it in-game (tick = ON, untick = OFF)."
                : $"AOBMaker refused '{desc}'.";
            _log.Info($"Teleport See-through toggle-script -> CE via AOBMaker (ok={pushed.Created}, was there={pushed.Skipped})");
        }
        catch (Exception ex) { SetError(ex); _log.Error("Teleport push See-through script failed", ex); }
    }

    // ── Super Jump (force JumpZVelocity, Laufen) ───────────────────────

    private void ApplySuperJumpState(int state)
    {
        _superJumpActive = state is 1 or HeldPending;
        (SuperJumpState, SuperJumpBadgeColor) = state switch
        {
            HeldPending => HeldPendingBadge,
            1 => ("ON",          "#4EC9B0"),
            0 => ("OFF",         "#999999"),
            _ => ("Unavailable", "#C9A04E"),
        };
    }

    private void ApplySuperJumpReadout(MovementParams mp)
    {
        var k = mp.Jump;
        if ((!mp.HasCmc || !k.Resolved) && k.Active)
        {
            SuperJumpCurrentText = Res.Format("str.TP.StHeldPending", k.Multiplier.ToString("0.###", CultureInfo.InvariantCulture));
            ApplySuperJumpState(HeldPending);
            return;
        }
        if (!mp.HasCmc || !k.Resolved)
        {
            SuperJumpCurrentText = "Current: unavailable (no CharacterMovement on this pawn)";
            ApplySuperJumpState(-1);
            return;
        }
        SuperJumpCurrentText = k.Active
            ? string.Format(CultureInfo.InvariantCulture,
                "Current: {0:0.#} cm/s  (base {1:0.#} × {2:0.##} → ~{3:0}% height)",
                k.Current, k.Base, k.Multiplier, k.Multiplier * k.Multiplier * 100.0)
            : string.Format(CultureInfo.InvariantCulture, "Current: {0:0.#} cm/s JumpZVelocity", k.Current);
        ApplySuperJumpState(k.Active ? 1 : 0);
    }

    [RelayCommand]
    private Task ForceSuperJumpOnAsync()  => SetSuperJumpAsync(wantOn: true);

    [RelayCommand]
    private Task ForceSuperJumpOffAsync() => SetSuperJumpAsync(wantOn: false);

    /// <summary>Reset Super Jump: turn the override off AND snap the height slider
    /// back to 100% (parity with the Move Speed / Gravity Reset buttons).</summary>
    [RelayCommand]
    private async Task ResetSuperJumpAsync()
    {
        SuperJumpExponent = 0.0;
        await ResetSuperJumpInternalAsync();
    }

    /// <summary>↻ — re-read the live JumpZVelocity + override state.</summary>
    [RelayCommand]
    private async Task RefreshSuperJumpAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var mp = await _dump.GetMovementParamsAsync();
            ApplySuperJumpReadout(mp);
            StatusText = mp.HasCmc ? "Read movement params."
                : "No CharacterMovement on the current pawn.";
        }
        catch (Exception ex)
        {
            ApplySuperJumpState(-1);
            SetError(ex);
            _log.Error("Teleport RefreshSuperJump failed", ex);
        }
        finally { IsBusy = false; }
    }

    /// <summary>Toggle the high-jump override (for the global hotkey): ON applies
    /// the slider's jump-height multiplier and holds it; OFF restores the base.</summary>
    private Task SetSuperJumpAsync(bool wantOn)
        => wantOn ? ApplySuperJumpInternalAsync() : ResetSuperJumpInternalAsync();

    private async Task ApplySuperJumpInternalAsync()
    {
        if (!IsConnected) return;
        // Apply the VELOCITY multiplier = √(height multiplier); apex height ∝ v².
        double velMult = SuperJumpVelocityMultiplier;
        double heightPct = SuperJumpHeightMultiplier * 100.0;
        try
        {
            IsBusy = true;
            ClearError();
            var r = await _dump.SetMovementMultiplierAsync("jump", velMult);
            var mp = await _dump.GetMovementParamsAsync();
            ApplySuperJumpReadout(mp);
            StatusText = r.State switch
            {
                1   => string.Format(CultureInfo.InvariantCulture,
                         "✓ Super Jump ON — ~{0:0}% jump height (JumpZVelocity ×{1:0.##}).", heightPct, velMult),
                < 0 => OverrideRefused("Super Jump", r.State, NoPawnText),
                _   => "Super Jump is off.",
            };
        }
        catch (Exception ex)
        {
            SetError(ex);
            StatusText = $"Super Jump ON failed: {ex.Message}";
            _log.Error("Teleport ApplySuperJump failed", ex);
        }
        finally { IsBusy = false; }
    }

    private async Task ResetSuperJumpInternalAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            await _dump.ResetMovementAsync("jump");
            var mp = await _dump.GetMovementParamsAsync();
            ApplySuperJumpReadout(mp);
            StatusText = "Super Jump OFF — jump velocity restored to base.";
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error("Teleport ResetSuperJump failed", ex);
        }
        finally { IsBusy = false; }
    }

    /// <summary>Locate the JumpZVelocity field in GWorld.</summary>
    [RelayCommand]
    private async Task LocateSuperJumpInGWorldAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var mp = await _dump.GetMovementParamsAsync();
            ApplySuperJumpReadout(mp);
            var k = mp.Jump;
            if (!k.HasAddr)
            {
                StatusText = "No JumpZVelocity field to locate (this pawn has no CharacterMovement).";
                return;
            }
            StatusText = $"Locating {k.FieldName} {k.OwnerAddr}+0x{k.FieldOffset:X} in GWorld…";
            LocateValueInGWorld?.Invoke(k.OwnerAddr, k.FieldOffset, k.FieldName);
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error("Teleport LocateSuperJump failed", ex);
        }
        finally { IsBusy = false; }
    }

    // ── Gravity Direction (force GravityDirection vector, Laufen — UE5.3+) ──

    // [W2-GRAVDIR-VERDICT] -2 is the PERMANENT verdict (a CMC with no reflected GravityDirection: pre-5.3).
    // Any other negative is "not known right now" -- no pawn, a reset, a failed read -- and stays Unknown.
    private const int GravDirUnavailable = -2;

    private void ApplyGravDirState(int state)
    {
        _gravDirActive = state is 1 or HeldPending;
        (GravDirState, GravDirBadgeColor) = state switch
        {
            HeldPending        => HeldPendingBadge,
            1                  => ("ON",          "#4EC9B0"),
            0                  => ("OFF",         "#999999"),
            GravDirUnavailable => ("Unavailable", "#C9A04E"),   // pre-5.3 / no reflected GravityDirection
            _                  => ("Unknown",     "#888888"),   // no pawn right now / reset / failed read
        };
    }

    private void ApplyGravDirReadout(MovementParams mp)
    {
        var g = mp.GravityDirection;
        // [W2-GRAVDIR-VERDICT] Two different answers, and only one is about the engine. No CMC at this
        // instant (menu, loading, cutscene, spectator, vehicle pawn) is transient; a CMC WITHOUT a
        // reflected GravityDirection is the pre-5.3 verdict.
        if (!mp.HasCmc && g.Active)
        {
            GravDirCurrentText = Res.Get("str.TP.StDirHeldPending");
            ApplyGravDirState(HeldPending);
            return;
        }
        if (!mp.HasCmc)
        {
            GravDirCurrentText = "Current: — (no pawn / no CharacterMovement right now; enter gameplay).";
            ApplyGravDirState(-1);
            return;
        }
        if (!g.Resolved)
        {
            GravDirCurrentText = "Current: unavailable (needs UE5.3+ with a reflected GravityDirection).";
            ApplyGravDirState(GravDirUnavailable);
            return;
        }
        GravDirCurrentText = string.Format(CultureInfo.InvariantCulture,
            "Current: ({0:0.00}, {1:0.00}, {2:0.00})", g.X, g.Y, g.Z);
        ApplyGravDirState(g.Active ? 1 : 0);
    }

    /// <summary>↻ — re-read the live gravity direction + override state.</summary>
    [RelayCommand]
    private async Task RefreshGravDirAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var mp = await _dump.GetMovementParamsAsync();
            ApplyGravDirReadout(mp);
            StatusText = !mp.HasCmc
                ? "Gravity direction: no pawn / no CharacterMovement right now (enter gameplay first)."
                : mp.GravityDirection.Resolved
                    ? "Read gravity direction."
                    : "Gravity direction unavailable (needs UE5.3+ with a reflected GravityDirection).";   // [W2-GRAVDIR-VERDICT]
        }
        catch (Exception ex)
        {
            ApplyGravDirState(-1);
            SetError(ex);
            _log.Error("Teleport RefreshGravDir failed", ex);
        }
        finally { IsBusy = false; }
    }

    /// <summary>Apply the slider direction (X/Y/Z in [-1,1]) and hold it. The DLL
    /// normalizes; (0,0,0) is treated as OFF.</summary>
    [RelayCommand]
    private async Task ApplyGravDirAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var r = await _dump.SetGravityDirectionAsync(GravDirX, GravDirY, GravDirZ);
            var mp = await _dump.GetMovementParamsAsync();
            ApplyGravDirReadout(mp);
            var g = mp.GravityDirection;
            StatusText = r.State switch
            {
                1 => string.Format(CultureInfo.InvariantCulture,
                       "✓ Gravity direction held at ({0:0.00}, {1:0.00}, {2:0.00}).", g.X, g.Y, g.Z),
                0 => "Gravity direction off (a zero vector = off).",
                // [W2-GRAVDIR-VERDICT] The verdict needs BOTH signals. `resolved` alone comes from a fresh
                // read and is false with no pawn as well as on a pre-5.3 engine; -4 alone is also returned
                // when the pawn / CMC class lookup or the vector read fails, or a component is not a finite
                // number (Laufen.cpp ResolveCtx, SetGravityDirection). So: the set refused on reflection AND a live CMC lacks the field.
                _ when r.State == Constants.LaufenErrReflect && mp.HasCmc && !g.Resolved
                    => "Gravity direction unavailable — needs UE5.3+ (no reflected GravityDirection).",
                _ => OverrideRefused("Gravity direction", r.State,
                         "Gravity direction: no pawn / no CharacterMovement (enter gameplay first)."),
            };
        }
        catch (Exception ex)
        {
            SetError(ex);
            StatusText = $"Apply gravity direction failed: {ex.Message}";
            _log.Error("Teleport ApplyGravDir failed", ex);
        }
        finally { IsBusy = false; }
    }

    /// <summary>Restore gravity direction to the captured default + reset sliders
    /// to (0,0,-1) = straight down.</summary>
    [RelayCommand]
    private async Task ResetGravDirAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            await _dump.ResetGravityDirectionAsync();
            GravDirX = 0; GravDirY = 0; GravDirZ = -1;   // sliders back to "down"
            var mp = await _dump.GetMovementParamsAsync();
            ApplyGravDirReadout(mp);
            StatusText = "Gravity direction restored to the game default.";
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error("Teleport ResetGravDir failed", ex);
        }
        finally { IsBusy = false; }
    }

    /// <summary>Locate the GravityDirection FVector in GWorld.</summary>
    [RelayCommand]
    private async Task LocateGravDirInGWorldAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var mp = await _dump.GetMovementParamsAsync();
            ApplyGravDirReadout(mp);
            var g = mp.GravityDirection;
            if (!g.HasAddr)
            {
                // [W2-GRAVDIR-VERDICT] The readout's split, here too. No CMC right now
                // is transient; only a CMC WITHOUT the reflected field is the pre-5.3 verdict.
                StatusText = !mp.HasCmc
                    ? "Gravity direction: no pawn / no CharacterMovement right now (enter gameplay first)."
                    : !g.Resolved
                        ? "No GravityDirection field to locate (needs UE5.3+)."
                        : "The GravityDirection field resolved without an address — press ↻ and try again.";
                return;
            }
            StatusText = $"Locating {g.FieldName} {g.OwnerAddr}+0x{g.FieldOffset:X} in GWorld…";
            LocateValueInGWorld?.Invoke(g.OwnerAddr, g.FieldOffset, g.FieldName);
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error("Teleport LocateGravDir failed", ex);
        }
        finally { IsBusy = false; }
    }

    // ── Directional + explicit-coordinate teleport ─────────────────────

    /// <summary>Teleport along the pawn's facing by RelativeDistance uu (negative
    /// = backward). Horizontal keeps Z; otherwise follows pitch. Undoable via
    /// Recall last.</summary>
    [RelayCommand]
    private async Task TeleportRelativeAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var p = await _dump.TeleportRelativeAsync(RelativeDistance, RelativeHorizontal);
            if (p.Code == TeleportCodes.ParentRelative)   // [TELEPORT-RECALL-PARENTREL]
            {
                StatusText = RelativeParentRelativeText;
                return;
            }
            if (p.Code != TeleportCodes.Ok)
            {
                StatusText = $"TP facing: {TeleportCodes.Describe(p.Code)}";
                return;
            }
            // ⛔ DO NOT PAINT A LANDING NOBODY MEASURED. When the post-move re-read
            // fails the DLL says so (LandingUnknown) rather than publishing (0,0,0); calling ApplyPose
            // there would overwrite the live X/Y/Z with zeros the user can copy into the
            // coords box or save as a marker. The move itself succeeded.
            // [TPREL-ZEROPOSE-2026-09-10]
            if (p.LandingUnknown)
            {
                StatusText = string.Format(CultureInfo.InvariantCulture,
                    "Teleported {0:0.#} uu {1} — but the landing could not be read back, "
                    + "so the coordinates below are unchanged. Press Refresh to re-read.",
                    RelativeDistance, RelativeHorizontal ? "horizontally" : "in 3D");
                return;
            }
            ApplyPose(p);
            StatusText = string.Format(CultureInfo.InvariantCulture,
                "Teleported {0:0.#} uu {1} → ({2:0.0}, {3:0.0}, {4:0.0}).",
                RelativeDistance, RelativeHorizontal ? "horizontally" : "in 3D",
                p.X, p.Y, p.Z);
        }
        catch (Exception ex) { SetError(ex); _log.Error("Teleport Relative failed", ex); }
        finally { IsBusy = false; }
    }

    /// <summary>Force-teleport to the explicit X/Y/Z (and optional rotation) — no
    /// map check. Undoable via Recall last.</summary>
    [RelayCommand]
    private async Task TeleportToCoordsAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var r = CoordSetRotation
                ? await _dump.TeleportRecallExplicitAsync(CoordX, CoordY, CoordZ,
                    CoordPitch, CoordYaw, CoordRoll)
                : await _dump.TeleportRecallExplicitAsync(CoordX, CoordY, CoordZ);
            if (r.Code != TeleportCodes.Ok)
            {
                StatusText = $"TP to coords: {TeleportCodes.Describe(r.Code)}";
                return;
            }
            await RefreshCurrentMapAsync();   // [TPCOORD-DIST-STALE-2026-12-30]
            StatusText = r.Tier == TeleportCodes.TierNotThere
                ? TeleportCodes.NotThereText(string.Format(CultureInfo.InvariantCulture, "({0:0.0}, {1:0.0}, {2:0.0})",
                    CoordX, CoordY, CoordZ))
                : string.Format(CultureInfo.InvariantCulture,
                r.Tier == 2
                    ? "Teleported to ({0:0.0}, {1:0.0}, {2:0.0}) (raw write — game may snap back)."
                    : "Teleported to ({0:0.0}, {1:0.0}, {2:0.0}).",
                CoordX, CoordY, CoordZ);
        }
        catch (Exception ex) { SetError(ex); _log.Error("Teleport ToCoords failed", ex); }
        finally { IsBusy = false; }
    }

    /// <summary>Populate the X/Y/Z (and rotation) fields from the current pose.</summary>
    [RelayCommand]
    private async Task FillCoordsFromCurrentAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var p = await _dump.TeleportGetPoseAsync();
            if (p.Code != TeleportCodes.Ok)
            {
                StatusText = TeleportCodes.Describe(p.Code);
                return;
            }
            ApplyPoseAndMovement(p);
            if (p.ParentRelative)   // [TELEPORT-RECALL-PARENTREL] the boxes cannot carry the flag
            {
                StatusText = CoordFillParentRelativeText;
                return;
            }
            CoordX = p.X; CoordY = p.Y; CoordZ = p.Z;
            CoordPitch = p.Pitch; CoordYaw = p.Yaw; CoordRoll = p.Roll;
            StatusText = "Filled coordinates from the current pose.";
        }
        catch (Exception ex) { SetError(ex); _log.Error("Teleport FillCoords failed", ex); }
        finally { IsBusy = false; }
    }

    // ══════════════════════════════════════════════════════════════════
    //  Coordinate Library — docs/teleport-coord-library-spec.md
    //
    //  An unlimited, labelled + grouped list of positions, persisted PER GAME
    //  by exe module name. Separate from the 3 DLL marker slots by design: those
    //  live in the DLL, are hotkey-driven and survive a UI restart; this is a
    //  UI-side curated list. Teleporting reuses the existing explicit-coordinate
    //  path, so nothing DLL-side changes.
    // ══════════════════════════════════════════════════════════════════

    /// <summary>Every entry for the active game (the model). The grid binds to
    /// <see cref="CoordResults"/>, which is this filtered.</summary>
    private readonly List<CoordEntry> _coordAll = new();

    /// <summary>Filtered + sorted rows shown in the grid.</summary>
    public ObservableCollection<CoordRow> CoordResults { get; } = new();

    /// <summary>Group names offered by the Group filter combo ("(all)" first).</summary>
    public ObservableCollection<string> CoordGroups { get; } = new();

    /// <summary>Per-session remembered filter keywords (LRU) for the box's
    /// AutoCompleteBox suggestions. The match count is client-side and synchronous,
    /// so Schedule (not Commit) is the correct hook.</summary>
    private readonly KeywordSearchMemory _coordFilterMemory;
    public ObservableCollection<string> CoordFilterHistory => _coordFilterMemory.History;

    private readonly CoordinateLibraryStore? _coordStore;

    /// <summary>
    /// Composition-root probe. False means the VM was built without a
    /// <see cref="CoordinateLibraryStore"/>, in which case every persistence path
    /// below silently no-ops and the whole library dies with the process.
    ///
    /// This exists because the omission is silent: App builds
    /// <c>MainWindowViewModel</c> with positional arguments, and an omitted one binds
    /// to its optional default instead of failing to compile. Asserted by
    /// <c>CompositionRootWiringTests</c>; not used by the UI.
    /// </summary>
    internal bool HasCoordStore => _coordStore != null;

    // ── Block AI writes ([MCP-WRITE-GRANTS-2026-11-14] §4.10) ──

    /// <summary>The "Block AI writes" switch: while ticked, every MCP server refuses every change but an OFF or a reset
    /// of its own holds, and each tick ends every AI session's grants. The cards' OFF and Reset then take back what an
    /// AI holds. A tick whose save did not land is put back, with a status line, since the servers never saw it.
    /// </summary>
    public bool BlockAiWrites
    {
        get => _aiWriteBlock?.IsBlocked ?? false;
        set
        {
            if (_aiWriteBlock == null || _aiWriteBlock.IsBlocked == value) return;
            if (!_aiWriteBlock.TrySetBlocked(value))
                StatusText = BlockAiSaveFailedText;
            OnPropertyChanged();   // the box shows what the file holds, whether or not the save landed
        }
    }

    /// <summary>Whether the window was given the switch (CompositionRootWiringTests; the view shows it only then).
    /// </summary>
    public bool HasAiWriteBlock => _aiWriteBlock != null;

    // ── Who else holds each card's feature ([MCP-WRITE-GRANTS-2026-11-14] §4.10) ──
    // Grants take the per-call prompt away, so the window must show what an AI session holds, as a ticked CE record
    // shows in CE. get_holds (DLL 3704+) names each hold's holder; every HoldsPollInterval while connected to such a DLL,
    // each card's *HolderText says who other than this window holds its feature (HolderText's words), and a card
    // someone else holds is read again, so its badge follows what they do. The card's OFF or Reset still takes it over:
    // the window's requests carry no if_free. Quiet like the connect prime: no StatusText, no IsBusy, no slider, and a
    // failed read changes nothing.
    [ObservableProperty] private string _debugCameraHolderText = "";
    [ObservableProperty] private string _godModeHolderText = "";
    [ObservableProperty] private string _stealthHolderText = "";
    [ObservableProperty] private string _foregroundLockHolderText = "";
    [ObservableProperty] private string _moveSpeedHolderText = "";
    [ObservableProperty] private string _worldTimeHolderText = "";
    [ObservableProperty] private string _pawnTimeHolderText = "";
    [ObservableProperty] private string _gravityHolderText = "";
    [ObservableProperty] private string _superJumpHolderText = "";
    [ObservableProperty] private string _flyHolderText = "";
    [ObservableProperty] private string _seeThroughHolderText = "";
    [ObservableProperty] private string _gravDirHolderText = "";
    internal static readonly TimeSpan HoldsPollInterval = TimeSpan.FromSeconds(2);
    private Avalonia.Threading.DispatcherTimer? _holdsTimer;
    private bool _holdsSupported;      // the connected DLL answers get_holds: set from its engine state, cleared on disconnect
    private bool _holdsBusy;           // one poll at a time: back-to-back polls would pile up behind a slow pipe
    private int _holdsGen;             // bumped on disconnect, so a reply from before it is dropped
    private bool _holdsBaseline;       // a start's first poll only records: the connect prime has just read every card
    private bool _holdsFailureLogged;  // a failing read is logged once per connection, not every two seconds
    private readonly HashSet<string> _foreignHolds = new(StringComparer.Ordinal);   // labelled by the last poll
    // A card read owed and not yet made: the poll met a command, or the read failed. Carried until it is made, since
    // the read after a holder lets go is the only one that shows the card as it is now.
    private readonly HashSet<string> _rereadOwed = new(StringComparer.Ordinal);
    private const string SeeThroughHoldKey = "see-through";   // a key of this class's own: See-through has no hold name

    private static readonly string[] MovementHolds =
    {
        Constants.HoldMovementPrefix + "walk_speed", Constants.HoldMovementPrefix + "gravity",
        Constants.HoldMovementPrefix + "jump", Constants.HoldGravityDirection,
    };
    private static readonly string[] TimeHolds = { Constants.HoldTimePrefix + "global", Constants.HoldTimePrefix + "pawn" };

    /// <summary>Whether the poll's timer runs (tests: no dispatcher loop runs in a unit test, so it never ticks).
    /// </summary>
    internal bool HoldsPollRunning => _holdsTimer?.IsEnabled ?? false;

    /// <summary>The poll timer's interval, null before the first start (tests).</summary>
    internal TimeSpan? HoldsTimerInterval => _holdsTimer?.Interval;

    /// <summary>The poll a start makes at once, for tests to await rather than sleep (the ConnectPrime pattern).</summary>
    internal Task HoldsFirstPoll { get; private set; } = Task.CompletedTask;

    private void StartHoldsPoll()
    {
        if (_disposed) return;
        if (_holdsTimer == null)
        {
            _holdsTimer = new Avalonia.Threading.DispatcherTimer { Interval = HoldsPollInterval };
            _holdsTimer.Tick += HoldsTick;
        }
        if (_holdsTimer.IsEnabled) return;   // a connect reports itself twice, and a rescan sets the engine state again
        _holdsBaseline = true;
        _holdsTimer.Start();
        HoldsFirstPoll = PollHoldsOnceAsync();
    }

    /// <summary>On disconnect nothing is known about who holds what: the poll stops and every label clears.</summary>
    private void EndHoldsPoll()
    {
        _holdsTimer?.Stop();
        _holdsSupported = false;
        _holdsGen++;
        _holdsFailureLogged = false;
        _foreignHolds.Clear();
        _rereadOwed.Clear();
        DebugCameraHolderText = "";
        GodModeHolderText = "";
        StealthHolderText = "";
        ForegroundLockHolderText = "";
        MoveSpeedHolderText = "";
        WorldTimeHolderText = "";
        PawnTimeHolderText = "";
        GravityHolderText = "";
        SuperJumpHolderText = "";
        FlyHolderText = "";
        SeeThroughHolderText = "";
        GravDirHolderText = "";
    }

    private async void HoldsTick(object? sender, EventArgs e)
    {
        try { await PollHoldsOnceAsync(); }
        catch (Exception ex) { _log.Error("Teleport holders poll failed", ex); }
    }

    /// <summary>One poll: get_holds (and See-through's claims while its card shows), the labels, then a read of each
    /// card someone else holds or held until now. Internal: the test seam, as the timer never ticks in a unit test.
    /// </summary>
    internal async Task PollHoldsOnceAsync()
    {
        // The switch can change in another window or by hand: the box must not show a tick the servers do not see.
        await ReloadAiWriteBlockAsync();
        if (!IsConnected || !_holdsSupported || _holdsBusy) return;
        _holdsBusy = true;
        int gen = _holdsGen;
        try
        {
            HoldsReport? report;
            try { report = await _dump.GetHoldsAsync(); }
            catch (Exception ex) { LogHoldsFailure(ex); return; }
            if (report is null || gen != _holdsGen || !IsConnected) return;

            SeeThroughStatus? seeThrough = null;
            if (ExperimentalEnabled)
            {
                try { seeThrough = await _dump.SeeThroughGetStateAsync(); }
                catch (Exception ex) { LogHoldsFailure(ex); }
                if (gen != _holdsGen || !IsConnected) return;
            }

            var exited = await ExitedHolderPidsAsync(report);
            if (gen != _holdsGen || !IsConnected) return;

            var foreign = ApplyHolders(report, exited);
            if (seeThrough is not null)
            {
                SeeThroughHolderText = HolderText.ForSeeThrough(seeThrough);
                if (SeeThroughHolderText.Length > 0) foreign.Add(SeeThroughHoldKey);
            }
            else if (ExperimentalEnabled && _foreignHolds.Contains(SeeThroughHoldKey))
            {
                foreign.Add(SeeThroughHoldKey);   // its read failed: the label and the hold stay as the last poll knew
            }

            // Read again what someone else holds, or held until the last poll: a value changed inside a hold changes
            // neither its holder nor its state, and a release leaves the card showing theirs. Not on a start's first
            // poll, and not while a command runs, whose own readout must stand: that read is owed to the next poll.
            var reread = new HashSet<string>(foreign, StringComparer.Ordinal);
            reread.UnionWith(_foreignHolds);
            reread.UnionWith(_rereadOwed);
            _foreignHolds.Clear();
            _foreignHolds.UnionWith(foreign);
            _rereadOwed.Clear();
            bool baseline = _holdsBaseline;
            _holdsBaseline = false;
            if (baseline || reread.Count == 0) return;
            if (IsBusy)
            {
                _rereadOwed.UnionWith(reread);
                return;
            }
            var missed = await RereadHeldCardsAsync(reread, report, seeThrough, gen);
            if (gen == _holdsGen) _rereadOwed.UnionWith(missed);
        }
        finally
        {
            _holdsBusy = false;
        }
    }

    /// <summary>Each card's label from the report; returns the holds someone other than this window holds.</summary>
    private HashSet<string> ApplyHolders(HoldsReport report, HashSet<long> exited)
    {
        var foreign = new HashSet<string>(StringComparer.Ordinal);
        string Label(string hold)
        {
            string text = HolderText.For(report.Find(hold), exited.Contains);
            if (text.Length > 0) foreign.Add(hold);
            return text;
        }
        DebugCameraHolderText = Label(Constants.HoldDebugCamera);
        GodModeHolderText = Label(Constants.HoldGodMode);
        ForegroundLockHolderText = Label(Constants.HoldForegroundLock);
        FlyHolderText = Label(Constants.HoldFly);
        GravDirHolderText = Label(Constants.HoldGravityDirection);
        MoveSpeedHolderText = Label(MovementHolds[0]);
        GravityHolderText = Label(MovementHolds[1]);
        SuperJumpHolderText = Label(MovementHolds[2]);
        WorldTimeHolderText = Label(TimeHolds[0]);
        PawnTimeHolderText = Label(TimeHolds[1]);
        // The DLL names a job by the class and field exactly as sent: a job on another spelling is another job, which
        // this card's Reset would not end.
        StealthHolderText = _stealthCandidate is { } c ? Label(StealthJobHold(c)) : "";
        // A job on the card's meter exists now, whoever holds it: the chip says Reset ends it, so Reset must send.
        if (StealthHolderText.Length > 0) _stealthNoneHeld = false;
        return foreign;
    }

    private static string StealthJobHold(UE5DumpUI.Models.StealthCandidate c)
        => Constants.HoldForceFieldPrefix + c.ClassName + Constants.HoldForceFieldSeparator + c.FieldName;

    /// <summary>The Stealth card's badge from the DLL's forced fields, for a job on its meter that someone else holds
    /// or held: the connect prime's read searches the pawn's components, which a poll every two seconds must not.
    /// Matched whole and ordinally, as the DLL names the job.</summary>
    private void ApplyStealthJob(IReadOnlyList<ForcedFieldInfo> forced, UE5DumpUI.Models.StealthCandidate c)
    {
        ForcedFieldInfo? job = null;
        foreach (var f in forced)
        {
            if (string.Equals(f.ClassName, c.ClassName, StringComparison.Ordinal)
                && string.Equals(f.FieldName, c.FieldName, StringComparison.Ordinal))
            {
                job = f;
                break;
            }
        }
        // [STEALTH-RESET-STALE-HELD] The readout follows the badge: the meter's name, and the value only while a job
        // holds one.
        if (job is null)
        {
            // No job on the meter: nothing for Reset to release, and nothing of the card's own still armed.
            _stealthNoneHeld = true;
            _stealthArmed = false;
            ApplyStealthState(0);
            StealthFieldText = $"{c.ClassName}::{c.FieldName}";
            return;
        }
        _stealthNoneHeld = false;
        StealthFieldText = job.Kind == "numeric"
            ? FormattableString.Invariant($"{c.ClassName}::{c.FieldName} = {job.Value:0.###} (held)")
            : $"{c.ClassName}::{c.FieldName} (held)";
        // Held at 0 is what this card's Hold does; any other value is a hold this card would not show as its own. A
        // job with no live instance yet is armed, as the card's own Hold says it: Solide applies it once one spawns.
        if (job.Kind != "numeric" || job.Value != 0) ApplyStealthState(-1);
        else if (job.Held == 0) (StealthState, StealthBadgeColor) = (StealthArmedState, "#E0A050");
        else ApplyStealthState(1);
    }

    /// <summary>The card reads the connect prime makes, for the holds given, each dropped if a disconnect or a
    /// command came in between; the Stealth card's from the forced fields alone (<see cref="ApplyStealthJob"/>). Returns
    /// the holds whose read was not made, which the poll owes to the next one; a card hidden by the experimental switch
    /// owes none.</summary>
    private async Task<HashSet<string>> RereadHeldCardsAsync(HashSet<string> holds, HoldsReport report,
        SeeThroughStatus? seeThrough, int gen)
    {
        var missed = new HashSet<string>(StringComparer.Ordinal);
        bool Current() => gen == _holdsGen && IsConnected && !IsBusy;
        async Task Read<T>(string[] group, Func<Task<T>> fetch, Action<T> apply)
        {
            if (!holds.Overlaps(group)) return;
            bool made = false;
            if (Current())
            {
                try
                {
                    var value = await fetch();
                    if (Current())
                    {
                        apply(value);
                        made = true;
                    }
                }
                catch (Exception ex)
                {
                    LogHoldsFailure(ex);
                }
            }
            if (!made)
                foreach (var hold in group)
                    if (holds.Contains(hold)) missed.Add(hold);
        }

        await Read(new[] { Constants.HoldGodMode }, () => _dump.GetProtectStateAsync(), ApplyProtectState);
        if (holds.Contains(Constants.HoldDebugCamera) && report.Find(Constants.HoldDebugCamera) is
            { Pending: true, Active: false })
        {
            // [W3-DEBUGCAM-QUEUED] An ON still on its way reads OFF until its toggle runs: shown queued, whoever sent or
            // joined it, and read once it has run.
            if (Current()) ApplyDebugCameraState(Constants.DebugCameraToggleQueuedResult);
            missed.Add(Constants.HoldDebugCamera);
        }
        else
        {
            await Read(new[] { Constants.HoldDebugCamera }, () => _dump.GetDebugCameraStateAsync(),
                s => ApplyDebugCameraState(s));
        }
        await Read(MovementHolds, () => _dump.GetMovementParamsAsync(), mp =>
        {
            ApplyMoveSpeedReadout(mp);
            ApplyGravityReadout(mp);
            ApplySuperJumpReadout(mp);
            ApplyGravDirReadout(mp);
        });
        // The readout, never the sliders.
        await Read(TimeHolds, () => _dump.GetTimeStateAsync(), ApplyTimeDilationReadout);
        if (_stealthCandidate is { } meter)
            await Read(new[] { StealthJobHold(meter) }, () => _dump.GetForcedFieldsAsync(),
                forced => ApplyStealthJob(forced, meter));
        if (ExperimentalEnabled)
        {
            await Read(new[] { Constants.HoldForegroundLock }, () => _dump.GetForegroundLockAsync(),
                ApplyForegroundLockState);
            await Read(new[] { Constants.HoldFly }, () => _dump.FlyGetStateAsync(), ApplyFlyReadout);
            if (holds.Contains(SeeThroughHoldKey))
            {
                if (seeThrough is not null && Current()) ApplySeeThroughReadout(seeThrough);
                else missed.Add(SeeThroughHoldKey);
            }
        }
        return missed;
    }

    /// <summary>The holds a card shows, by the DLL's names.</summary>
    private IEnumerable<string> CardHolds()
    {
        yield return Constants.HoldDebugCamera;
        yield return Constants.HoldGodMode;
        yield return Constants.HoldForegroundLock;
        yield return Constants.HoldFly;
        foreach (var hold in MovementHolds) yield return hold;
        foreach (var hold in TimeHolds) yield return hold;
        if (_stealthCandidate is { } c) yield return StealthJobHold(c);
    }

    /// <summary>Which pids holding a card's feature no longer run: typically this window's own holds from before a
    /// restart, which outlive it under the old pid. Asked anew on every poll, once per pid, since a pid that exited can
    /// be given to a new process; and off the UI thread, since each lookup lists every process and window.</summary>
    private async Task<HashSet<long>> ExitedHolderPidsAsync(HoldsReport report)
    {
        var pids = new HashSet<long>();
        foreach (var name in CardHolds())
            if (report.Find(name) is { InForce: true, Holder: { You: false, Pid: long pid } holder }
                && holder.Kind == Constants.HoldKindClient && pid > 0 && pid <= int.MaxValue)
                pids.Add(pid);
        if (pids.Count == 0) return pids;
        return await Task.Run(() =>
        {
            var exited = new HashSet<long>();
            foreach (var pid in pids)
            {
                try
                {
                    if (string.IsNullOrEmpty(_platform.DescribeProcess((int)pid).ImageName)) exited.Add(pid);
                }
                catch (Exception)
                {
                    // Unreadable is not exited: the holder is named as the DLL names it.
                }
            }
            return exited;
        });
    }

    private async Task ReloadAiWriteBlockAsync()
    {
        if (_aiWriteBlock == null) return;
        try { await _aiWriteBlock.ReloadAsync(); }
        catch (Exception ex) { _log.Error("Teleport: re-reading Block AI writes failed", ex); }
    }

    private void LogHoldsFailure(Exception ex)
    {
        if (_holdsFailureLogged) return;
        _holdsFailureLogged = true;
        _log.Warn($"Teleport holders poll: a read failed ({ex.Message}); the labels keep what they last showed.");
    }

    internal const string KeyBlockAiSaveFailed = "str.TP.BlockAiSaveFailed";
    internal static string BlockAiSaveFailedText => AobMakerStatus.Say(KeyBlockAiSaveFailed,
        "Block AI writes could not be saved, so AI sessions do not see the change and the box shows the switch as it was. Try again.");

    private void OnAiWriteBlockChanged(object? sender, EventArgs e) => OnPropertyChanged(nameof(BlockAiWrites));

    private string _activeCoordKey = "";

    /// <summary>[PATH-UI-LEGACY-QMARK] The module name that gave no library key (a lossy '?' name from an older
    /// DLL), or "". While set, adding to the library is refused with <see cref="CoordLibraryUnavailableText"/>
    /// instead of adding a row that is never saved.</summary>
    private string _coordUnusableModule = "";
    /// <summary>Under an older DLL: the file name of a library that name saved earlier, named in the
    /// refusal, or "".</summary>
    private string _coordLegacyFile = "";
    /// <summary>CoordStatus holds a refusal: the next usable load clears it.</summary>
    private bool _coordStatusIsRefusal;
    private bool _suppressCoordPersist;
    // Set only while ApplyCoordFilter re-selects the equivalent row after rebuilding
    // CoordResults, so the editor fields are not rewritten from the stored entry.
    private bool _suppressCoordEditorSync;

    /// <summary>Global-pointer symbols already pushed to CE via AOBMaker this session, for a plugin
    /// that cannot look in the table itself (<see cref="CeAddOnce.CanSkip"/>). Both
    /// symbols such a record registers are GLOBAL, so a second record for the same symbol shares
    /// them; one push per symbol per session is enough there, and a repeat click gets the clipboard
    /// fallback instead. Cleared on disconnect — a new game is a new table.</summary>
    private readonly HashSet<string> _pushedQuerySymbols = new(StringComparer.Ordinal);

    /// <summary>Card open/closed. Collapsed by default.</summary>
    [ObservableProperty] private bool _coordLibraryExpanded;

    [ObservableProperty] private string _coordFilterText = "";
    [ObservableProperty] private string _coordGroupFilter = CoordAllGroups;
    [ObservableProperty] private bool _coordCurrentMapOnly = true;

    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(HasSelectedCoord))]
    [NotifyPropertyChangedFor(nameof(SelectedCoordSummary))]
    private CoordRow? _selectedCoord;

    [ObservableProperty] private string _coordStatus = "";

    /// <summary>Extra height (uu) added to Z at teleport time so landing exactly on
    /// the captured floor plane does not drop the character through it. 0 = off.
    /// Library-wide, persisted, and baked into the Lua export (the picker teleports
    /// on its own, so it needs the value); deliberately absent from the CSV.</summary>
    [ObservableProperty] private double _coordZTolerance;
    [ObservableProperty] private string _editCoordLabel = "";
    [ObservableProperty] private string _editCoordGroup = "";

    /// <summary>Sentinel shown in the Group combo for "don't filter by group".</summary>
    public const string CoordAllGroups = "(all)";

    public bool HasSelectedCoord => SelectedCoord != null;

    /// <summary>"Coordinate Library (12 of 340)" — the card header.</summary>
    public string CoordLibraryHeader =>
        _coordAll.Count == CoordResults.Count
            ? $"Coordinate Library ({_coordAll.Count})"
            : $"Coordinate Library ({CoordResults.Count} of {_coordAll.Count})";

    /// <summary>"Chest 2 — Map01 — 1,204 uu away", or a cross-map warning.</summary>
    public string SelectedCoordSummary
    {
        get
        {
            var row = SelectedCoord;
            if (row == null) return "";
            var e = row.Entry;
            var where = string.IsNullOrEmpty(e.Map) ? "(no map)" : e.Map;
            if (!IsOnCurrentMap(e.Map))
                return $"{e.Label} — {where} — ⚠ different map (you are on '{PoseMap}')";
            return row.HasDistance
                ? $"{e.Label} — {where} — {row.Distance:N0} uu away"
                : $"{e.Label} — {where}";
        }
    }

    /// <summary>Live pose as raw doubles (the Pose* properties are display strings).
    /// Kept purely so the library's per-row distance has numbers to work with.</summary>
    private double _liveX, _liveY, _liveZ;
    private bool _hasLivePose;

    /// <summary>Map names are compared case-insensitively everywhere: CSV import
    /// makes Map user-authored ("map01" vs "Map01"), and an ordinal comparison would
    /// flag every imported row cross-map. See docs/teleport-coord-library-spec.md §3 D2.</summary>
    internal static bool IsSameMap(string? a, string? b) =>
        string.Equals(a ?? "", b ?? "", StringComparison.OrdinalIgnoreCase);

    /// <summary>[W2-TPREL-MAP] An UNKNOWN current map ("" -- before the first pose read, with no pawn,
    /// or disconnected) is not a different map: a row flag that read it as one would flag every row
    /// "you are on ''". One predicate shared by the current-map checks, so they cannot drift apart.</summary>
    private bool IsOnCurrentMap(string? entryMap) =>
        string.IsNullOrEmpty(PoseMap) || IsSameMap(entryMap, PoseMap);

    partial void OnCoordFilterTextChanged(string value)
    {
        ApplyCoordFilter(filterEdit: true);
        _coordFilterMemory.Schedule(value);
    }
    partial void OnCoordGroupFilterChanged(string value) => ApplyCoordFilter(filterEdit: true);
    partial void OnCoordZToleranceChanged(double value) => PersistCoordLibrary();
    partial void OnCoordCurrentMapOnlyChanged(bool value) => ApplyCoordFilter(filterEdit: true);

    /// <summary>Keeps the coordinate grid's selection and scroll position across filter edits
    /// [KEYWORD-BOX-VIEW-KEEP]; the panel attaches the grid to it. Keyed on the entry uid: every
    /// rebuild makes new rows for the same entries.</summary>
    public FilterViewKeeper CoordView { get; } = new()
    {
        KeyOf = o => o is CoordRow r ? r.Entry.Uid : o,
    };

    partial void OnSelectedCoordChanged(CoordRow? value)
    {
        OnPropertyChanged(nameof(CoordZToleranceValue));
        // Suppressed while ApplyCoordFilter restores the selection onto a rebuilt row —
        // that is not the user choosing a row, and treating it as one would wipe an
        // in-progress edit on every filter keystroke.
        if (_suppressCoordEditorSync) return;
        EditCoordLabel = value?.Entry.Label ?? "";
        EditCoordGroup = value?.Entry.Group ?? "";
    }

    /// <summary>
    /// Load the library for a game. Called explicitly by MainWindowViewModel AFTER
    /// SetEngineState, so the disk load is never a hidden side effect of pushing
    /// engine state (the LiveWalkerViewModel bookmark precedent).
    /// </summary>
    public void LoadCoordLibraryForGame(string? moduleName)
    {
        // Drop any un-applied import preview FIRST, before the no-store early-out: it
        // was diffed against the PREVIOUS game's library, so applying it here would
        // write those rows into this game's file. The card may even be hidden
        // (experimental gate off) while this fires, so the stale preview would not be
        // visible to cancel. Whether a store exists is irrelevant to that.
        if (_pendingImport != null || _pendingChanges != null)
        {
            _pendingImport = null;
            _pendingChanges = null;
            CoordImportPreview = "";
            OnPropertyChanged(nameof(HasPendingCoordImport));
        }

        if (_coordStore == null) return;
        _activeCoordKey = CoordinateLibraryStore.KeyFor(moduleName);
        _coordUnusableModule = !string.IsNullOrWhiteSpace(moduleName) && string.IsNullOrEmpty(_activeCoordKey)
            ? moduleName! : "";
        // [PATH-UI-LEGACY-QMARK] The key an older DLL's '?' report of this game keyed to.
        string legacyKey = CoordinateLibraryStore.LegacyKeyFor(moduleName);
        _coordLegacyFile = _coordUnusableModule.Length > 0 && _coordStore.Exists(legacyKey)
            ? Path.GetFileName(_coordStore.FilePathFor(legacyKey)) : "";
        bool wasRefusal = _coordStatusIsRefusal;
        _coordStatusIsRefusal = false;
        if (_coordUnusableModule.Length > 0)
        {
            CoordStatus = CoordLibraryUnavailableText();
            _coordStatusIsRefusal = true;
        }
        _suppressCoordPersist = true;
        try
        {
            _coordAll.Clear();
            SelectedCoord = null;
            if (!string.IsNullOrEmpty(_activeCoordKey))
            {
                var file = _coordStore.Load(_activeCoordKey);
                // Nothing saved under the real name yet, but the older DLL's key holds a library:
                // carry it over, and leave the old file as it was -- that key can be shared by another game whose
                // name the old DLL mangled the same way, so it is copied, never moved.
                string carriedFrom = "";
                // Only into a key that NEVER held a library: after Clear all (main file deleted, backups kept) the
                // rows must stay gone, not be carried over again on the next connect.
                if (!_coordStore.EverHadLibrary(_activeCoordKey) && legacyKey.Length > 0 && legacyKey != _activeCoordKey
                    && _coordStore.Exists(legacyKey))
                {
                    var legacy = _coordStore.Load(legacyKey);
                    if (legacy.Entries.Count > 0) { file = legacy; carriedFrom = legacyKey; }
                }
                foreach (var e in file.Entries) _coordAll.Add(e);
                CoordZTolerance = file.ZTolerance;
                _log.Info($"Coordinate library: loaded {_coordAll.Count} entries for '{_activeCoordKey}'"
                          + (carriedFrom.Length > 0 ? $" (carried over from '{carriedFrom}')" : ""));
                if (carriedFrom.Length > 0)
                {
                    _coordStore.Save(_activeCoordKey, CurrentCoordFile());
                    CoordStatus = $"Loaded {_coordAll.Count} coordinate(s) from "
                        + $"{Path.GetFileName(_coordStore.FilePathFor(carriedFrom))}, which an older UE5Dumper.dll saved "
                        + "for this game (it reported non-ASCII characters as '?'). They are now kept under this "
                        + "game's real name; the old file was left as it was. If they belong to another game, use "
                        + "Clear all.";
                }
                else if (wasRefusal)
                {
                    CoordStatus = "";   // the refusal's cause is gone
                }
            }
            RebuildCoordGroups();
            ApplyCoordFilter();
        }
        finally { _suppressCoordPersist = false; }
    }

    private void PersistCoordLibrary()
    {
        RefreshImportPreview();
        if (_coordStore == null || _suppressCoordPersist) return;
        if (string.IsNullOrEmpty(_activeCoordKey)) return;
        _coordStore.Save(_activeCoordKey, CurrentCoordFile());
    }

    /// <summary>The library the user is looking at, as a file. The one-shot backups are written
    /// from this, not copied from disk: after a <c>.bak</c> recovery the file on disk is still the
    /// corrupt one. [A1-COORD-BACKUP]</summary>
    private CoordinateLibraryFile CurrentCoordFile() => new()
    {
        Module = _activeCoordKey,
        Entries = _coordAll.ToList(),
        ZTolerance = CoordZTolerance,
    };

    /// <summary>All entries, newest-first insertion order preserved. Exposed for the
    /// export/import codecs and for tests.</summary>
    public IReadOnlyList<CoordEntry> CoordEntries => _coordAll;

    private void RebuildCoordGroups()
    {
        var keep = CoordGroupFilter;
        CoordGroups.Clear();
        CoordGroups.Add(CoordAllGroups);
        foreach (var g in _coordAll
                     .Select(e => e.Group)
                     .Where(g => !string.IsNullOrEmpty(g))
                     .Distinct(StringComparer.OrdinalIgnoreCase)
                     .OrderBy(g => g, StringComparer.OrdinalIgnoreCase))
        {
            CoordGroups.Add(g);
        }
        // Keep the user's selection if it still exists, else fall back to "(all)".
        CoordGroupFilter = CoordGroups.Contains(keep, StringComparer.OrdinalIgnoreCase)
            ? keep : CoordAllGroups;
    }

    /// <summary>
    /// Rebuild <see cref="CoordResults"/> from the model. Sort is Group asc, then
    /// Label NATURAL-ascending so "Chest 2" precedes "Chest 10". Ordering is
    /// controlled by insertion order (the repo's VM-side sort convention) — the grid
    /// preserves it.
    /// </summary>
    /// <param name="filterEdit">True from the filter controls: then the same entries, each
    /// still on the same side of the current-map check, keep their rows. Every other caller
    /// changed an entry in place (a rename, a re-capture) or the map, and needs new rows to
    /// repaint.</param>
    private void ApplyCoordFilter(bool filterEdit = false)
    {
        var keepUid = SelectedCoord?.Entry.Uid;

        var terms = ObjectTreeFilter.SplitTerms(CoordFilterText);
        bool byGroup = !string.Equals(CoordGroupFilter, CoordAllGroups, StringComparison.Ordinal)
                       && !string.IsNullOrEmpty(CoordGroupFilter);

        var matched = new List<CoordEntry>();
        foreach (var e in _coordAll)
        {
            if (CoordCurrentMapOnly && !IsOnCurrentMap(e.Map))
            {
                continue;
            }
            if (byGroup && !string.Equals(e.Group, CoordGroupFilter, StringComparison.OrdinalIgnoreCase))
                continue;
            // space = AND, term-level AND / field-level OR (project MUST-rule).
            if (terms.Length > 0 && !ObjectTreeFilter.MatchesAllTerms(terms, e.Label, e.Group, e.Map))
                continue;
            matched.Add(e);
        }

        matched.Sort(CompareForDisplay);

        bool same = filterEdit && CoordResults.Count == matched.Count;
        for (int i = 0; same && i < matched.Count; i++)
            same = ReferenceEquals(CoordResults[i].Entry, matched[i])
                   && CoordResults[i].OnCurrentMap == IsOnCurrentMap(matched[i].Map);

        CoordView.Update(() =>
        {
            // Detaching and RESTORING the selection must not look like the user PICKING a
            // row: the rebuild makes fresh CoordRow objects, so SelectedCoord always changes
            // reference and OnSelectedCoordChanged always fires — overwriting
            // EditCoordLabel/Group from the stored entry (with "" for the detach). This runs
            // per keystroke in the filter box, so typing while an edit is in progress
            // would silently revert it. Same shape as _suppressCoordPersist.
            _suppressCoordEditorSync = true;
            try
            {
                SelectedCoord = null;   // detach before clearing the selection-bound grid
                CoordResults.Clear();
                foreach (var e in matched)
                    CoordResults.Add(new CoordRow(e, IsOnCurrentMap(e.Map)));
                if (keepUid != null)
                    SelectedCoord = CoordResults.FirstOrDefault(r => r.Entry.Uid == keepUid);
            }
            finally { _suppressCoordEditorSync = false; }
        }, rowsChanged: !same, CoordFilterText, CoordGroupFilter);

        UpdateCoordDistances();
        OnPropertyChanged(nameof(CoordLibraryHeader));
    }

    private static int CompareForDisplay(CoordEntry a, CoordEntry b)
    {
        int g = string.Compare(a.Group, b.Group, StringComparison.OrdinalIgnoreCase);
        return g != 0 ? g : NaturalCompare(a.Label, b.Label);
    }

    /// <summary>Natural (human) ordering so "Chest 2" sorts before "Chest 10".
    /// Digit runs compare numerically, everything else case-insensitively.</summary>
    internal static int NaturalCompare(string? x, string? y)
    {
        string a = x ?? "", b = y ?? "";
        int i = 0, j = 0;
        while (i < a.Length && j < b.Length)
        {
            if (char.IsDigit(a[i]) && char.IsDigit(b[j]))
            {
                int si = i, sj = j;
                while (i < a.Length && char.IsDigit(a[i])) i++;
                while (j < b.Length && char.IsDigit(b[j])) j++;
                var da = a.AsSpan(si, i - si).TrimStart('0');
                var db = b.AsSpan(sj, j - sj).TrimStart('0');
                if (da.Length != db.Length) return da.Length - db.Length;
                int c = da.SequenceCompareTo(db);
                if (c != 0) return c;
            }
            else
            {
                int c = char.ToUpperInvariant(a[i]).CompareTo(char.ToUpperInvariant(b[j]));
                if (c != 0) return c;
                i++; j++;
            }
        }
        return (a.Length - i) - (b.Length - j);
    }

    /// <summary>Refresh the per-row distance from the last known pose. Free — the
    /// panel already polls get_pose every ~2 s.</summary>
    private void UpdateCoordDistances()
    {
        foreach (var row in CoordResults)
            row.SetDistanceFrom(_liveX, _liveY, _liveZ, _hasLivePose);
        OnPropertyChanged(nameof(SelectedCoordSummary));
    }

    // ── CRUD ────────────────────────────────────────────────────────────

    /// <summary>Capture the live pose as a new library entry.</summary>
    [RelayCommand]
    private async Task SaveCurrentPosToLibraryAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var p = await _dump.TeleportGetPoseAsync();
            if (p.Code != TeleportCodes.Ok)
            {
                CoordStatus = TeleportCodes.Describe(p.Code);
                return;
            }
            ApplyPoseAndMovement(p);
            if (p.ParentRelative)   // [TELEPORT-RECALL-PARENTREL] an entry cannot carry the flag
            {
                CoordStatus = LibParentRelativeText;
                return;
            }
            var entry = FromPose(p, NextCoordLabel(p.Map));
            if (!AddCoordEntry(entry)) return;
            CoordStatus = $"Saved '{entry.Label}' ({CoordPrecision.Text(entry.X)}, " +
                          $"{CoordPrecision.Text(entry.Y)}, {CoordPrecision.Text(entry.Z)}).";
            CoordLibraryExpanded = true;
        }
        catch (Exception ex) { SetError(ex); _log.Error("Coord library save-current failed", ex); }
        finally { IsBusy = false; }
    }

    /// <summary>Build an entry from a pose, applying the capture-time rounding that
    /// makes every wire format round-trip bit-exactly (D4 in docs/teleport-coord-library-spec.md).</summary>
    internal static CoordEntry FromPose(TeleportPose p, string label) => new()
    {
        Uid = NewCoordUid(),
        Label = label,
        Group = "",
        Map = p.Map ?? "",
        X = CoordPrecision.Round(p.X),
        Y = CoordPrecision.Round(p.Y),
        Z = CoordPrecision.Round(p.Z),
        Pitch = CoordPrecision.Round(p.Pitch),
        Yaw = CoordPrecision.Round(p.Yaw),
        Roll = CoordPrecision.Round(p.Roll),
    };

    /// <summary>Short opaque id. Not a GUID — it is emitted into Lua and CSV and read
    /// by humans, so keep it short. Collision-checked against the live library.</summary>
    private static string NewCoordUid()
    {
        Span<char> buf = stackalloc char[6];
        var rnd = Random.Shared;
        const string alphabet = "abcdefghijkmnpqrstuvwxyz23456789";  // no l/o/0/1
        for (int i = 0; i < buf.Length; i++) buf[i] = alphabet[rnd.Next(alphabet.Length)];
        return new string(buf);
    }

    private string UniqueUid()
    {
        for (int attempt = 0; attempt < 32; attempt++)
        {
            var uid = NewCoordUid();
            if (!_coordAll.Any(e => string.Equals(e.Uid, uid, StringComparison.Ordinal)))
                return uid;
        }
        return Guid.NewGuid().ToString("N")[..12];   // pathological fallback
    }

    private string NextCoordLabel(string? map)
    {
        var baseName = string.IsNullOrEmpty(map) ? "Position" : map!;
        for (int n = 1; ; n++)
        {
            var candidate = $"{baseName} {n}";
            if (!_coordAll.Any(e => string.Equals(e.Label, candidate, StringComparison.OrdinalIgnoreCase)))
                return candidate;
        }
    }

    /// <summary>[PATH-UI-LEGACY-QMARK] Says why the library cannot be used for this game, and that nothing was
    /// saved, rather than letting a row sit in memory as "Added" and vanish on the next launch.</summary>
    /// The remedy is complete: a running game holds its proxy (Update All cannot replace it) and a
    /// re-inject into it reattaches to the old DLL, so the game must be closed first. A library the old name
    /// saved is named: it is carried over after the update.
    private string CoordLibraryUnavailableText() =>
        $"Coordinate library unavailable: the connected DLL reports this game as '{_coordUnusableModule}', which "
        + "names no file (a UE5Dumper.dll older than this UI turns non-ASCII characters into '?'). Close the game, "
        + "update its proxy DLL (Proxy Deploy > Update All) or inject the current UE5Dumper.dll into a freshly "
        + "started game, then reconnect."
        + (_coordLegacyFile.Length > 0
            ? $" The library saved earlier under that name ({_coordLegacyFile}) is carried over then."
            : "")
        + " Nothing was saved.";

    /// <summary>True, with the reason in <see cref="CoordStatus"/>, when the library cannot be written: a lossy
    /// name, or no game yet -- entries are kept per game, so a row added before the first connect would be
    /// reported "Added", never saved, and cleared by that connect.</summary>
    private bool CoordLibraryRefused()
    {
        if (_coordStore == null || _activeCoordKey.Length > 0) return false;
        CoordStatus = _coordUnusableModule.Length > 0
            ? CoordLibraryUnavailableText()
            : "Coordinate library: connect to a game first -- entries are kept per game. Nothing was saved.";
        _coordStatusIsRefusal = true;
        return true;
    }

    /// <summary>Insert an entry, assigning a unique uid and normalising its text. False (nothing added) when the
    /// library is unavailable -- the caller must not report the row as added.</summary>
    private bool AddCoordEntry(CoordEntry entry)
    {
        if (CoordLibraryRefused()) return false;
        // Re-mint when the uid is EMPTY or ALREADY TAKEN. An incoming uid need not be
        // unique: duplicate a row in Excel and rename it, and the merge diff commits it as
        // Added (the uid match is consumed by row 1, the new label defeats the identity
        // match) — carrying the duplicate uid straight in.
        if (string.IsNullOrEmpty(entry.Uid) ||
            _coordAll.Any(e => string.Equals(e.Uid, entry.Uid, StringComparison.Ordinal)))
        {
            entry.Uid = UniqueUid();
        }
        entry.Label = CoordText.Normalize(entry.Label, CoordText.MaxLabelLength);
        entry.Group = CoordText.Normalize(entry.Group, CoordText.MaxGroupLength);
        _coordAll.Add(entry);
        PersistCoordLibrary();
        RebuildCoordGroups();
        ApplyCoordFilter();
        SelectedCoord = CoordResults.FirstOrDefault(r => r.Entry.Uid == entry.Uid);
        return true;
    }

    /// <summary>Add an entry from the "TP to coords" fields (manual entry).</summary>
    [RelayCommand]
    private async Task AddCoordFromFieldsAsync()
    {
        // [W2-TPREL-MAP] Read the map AT ADD TIME -- the rule the teleport guard already follows.
        // PoseMap is only as fresh as the last read, and is "" after a directional teleport or
        // before the first Refresh; that "" on disk would match no map ever again.
        if (IsConnected) await RefreshCurrentMapAsync();
        var entry = new CoordEntry
        {
            Label = NextCoordLabel(PoseMap),
            Map = PoseMap,
            X = CoordPrecision.Round(CoordX),
            Y = CoordPrecision.Round(CoordY),
            Z = CoordPrecision.Round(CoordZ),
            Pitch = CoordPrecision.Round(CoordPitch),
            Yaw = CoordPrecision.Round(CoordYaw),
            Roll = CoordPrecision.Round(CoordRoll),
        };
        if (!AddCoordEntry(entry)) return;
        CoordStatus = string.IsNullOrEmpty(entry.Map)
            ? $"Added '{entry.Label}' from the coordinate fields — with NO map: the current map is not "
              + "known right now (connect, or enter gameplay and press Refresh first)."
            : $"Added '{entry.Label}' from the coordinate fields.";
        CoordLibraryExpanded = true;
    }

    /// <summary>Apply the Label/Group editor to the selected entry.</summary>
    [RelayCommand]
    private void ApplyCoordEdit()
    {
        var row = SelectedCoord;
        if (row == null) return;

        var label = CoordText.Normalize(EditCoordLabel, CoordText.MaxLabelLength);
        if (label.Length == 0)
        {
            CoordStatus = "Label cannot be empty.";
            return;
        }
        // [B21-CSV-QUOTE-HOLES] A TYPED double quote is refused, not stored: the export escapes one
        // correctly, but a hand-edited CSV mis-splits on it and the import then stops. A field the
        // edit leaves unchanged keeps the quote it already holds (imported, or stored earlier), so
        // such an entry stays editable; any field the edit changes is new input. Counting quotes
        // instead would let a typed one through whenever the same edit deleted a stored one.
        // "Unchanged" is judged on the text as the editor showed it as well as normalized: a
        // stored value the import cut at a space no longer equals itself once Normalize trims it.
        static bool TypedQuote(string? edited, string next, string stored) =>
            next.Contains('"')
            && !string.Equals(edited ?? "", stored, StringComparison.Ordinal)
            && !string.Equals(next, stored, StringComparison.Ordinal);
        var group = CoordText.Normalize(EditCoordGroup, CoordText.MaxGroupLength);
        if (TypedQuote(EditCoordLabel, label, row.Entry.Label) || TypedQuote(EditCoordGroup, group, row.Entry.Group))
        {
            CoordStatus = CoordEditNoQuoteText;
            return;
        }
        bool mutated = CoordText.HasBlockedChars(EditCoordLabel) ||
                       CoordText.HasBlockedChars(EditCoordGroup);

        row.Entry.Label = label;
        row.Entry.Group = group;
        PersistCoordLibrary();
        RebuildCoordGroups();
        ApplyCoordFilter();
        CoordStatus = mutated
            ? $"Updated '{label}' (control characters were removed)."
            : $"Updated '{label}'.";
    }

    /// <summary>Re-capture the selected entry's coordinates from the live pose.</summary>
    [RelayCommand]
    private async Task UpdateCoordFromCurrentAsync()
    {
        var row = SelectedCoord;
        if (row == null || !IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var p = await _dump.TeleportGetPoseAsync();
            if (p.Code != TeleportCodes.Ok)
            {
                CoordStatus = TeleportCodes.Describe(p.Code);
                return;
            }
            ApplyPoseAndMovement(p);
            if (p.ParentRelative)   // [TELEPORT-RECALL-PARENTREL] an entry cannot carry the flag
            {
                CoordStatus = LibParentRelativeText;
                return;
            }
            var e = row.Entry;
            e.Map = p.Map ?? "";
            e.X = CoordPrecision.Round(p.X);
            e.Y = CoordPrecision.Round(p.Y);
            e.Z = CoordPrecision.Round(p.Z);
            e.Pitch = CoordPrecision.Round(p.Pitch);
            e.Yaw = CoordPrecision.Round(p.Yaw);
            e.Roll = CoordPrecision.Round(p.Roll);
            PersistCoordLibrary();
            ApplyCoordFilter();
            CoordStatus = $"'{e.Label}' updated to the current position.";
        }
        catch (Exception ex) { SetError(ex); _log.Error("Coord library update-from-current failed", ex); }
        finally { IsBusy = false; }
    }

    [RelayCommand]
    private void DuplicateCoord()
    {
        var row = SelectedCoord;
        if (row == null) return;
        var copy = row.Entry.Clone();
        copy.Uid = "";
        copy.Label = CoordText.Normalize(row.Entry.Label + " (copy)", CoordText.MaxLabelLength);
        if (!AddCoordEntry(copy)) return;
        CoordStatus = $"Duplicated as '{copy.Label}'.";
    }

    [RelayCommand]
    private void DeleteCoord()
    {
        var row = SelectedCoord;
        if (row == null) return;
        // Remove the entry the user actually selected, BY REFERENCE. RemoveAll-by-uid is
        // identical whenever uids are unique — so this is a no-op in the intended state —
        // but with a duplicate uid it would delete BOTH rows, persist immediately, and the
        // status line would name one of them.
        _coordAll.Remove(row.Entry);
        SelectedCoord = null;
        PersistCoordLibrary();
        RebuildCoordGroups();
        ApplyCoordFilter();
        CoordStatus = $"Deleted '{row.Entry.Label}'.";
    }

    /// <summary>
    /// Wipe the whole library for this game (file included).
    ///
    /// Unlike Delete/Duplicate this button has no <c>HasSelectedCoord</c> gate, so with
    /// nothing selected it is the only live button of the three and it sits next to
    /// Delete. Hence both guards: a confirmation, and a <c>.preclear.bak</c> written
    /// before the file goes. The backup is the load-bearing half — the rolling
    /// <c>.bak</c> is overwritten by the next Save, and a Z-tolerance nudge saves.
    /// </summary>
    [RelayCommand]
    private async Task ClearCoordLibraryAsync()
    {
        int n = _coordAll.Count;
        if (n == 0)
        {
            CoordStatus = Res.Get("str.TP.LibClear.Empty");
            return;
        }

        bool confirmed = await UE5DumpUI.Views.ConfirmDialog.ShowAsync(
            Res.Get("str.TP.LibClear.ConfirmTitle"),
            Res.Format("str.TP.LibClear.ConfirmMessage", n),
            Res.Get("str.TP.LibClear.ConfirmYes"));
        if (!confirmed) return;

        // Back up BEFORE anything is dropped, and only clear in-memory state once the
        // on-disk copy is safe to lose.
        var bak = _coordStore?.SavePreClearBackup(_activeCoordKey, CurrentCoordFile()) ?? "";

        _coordAll.Clear();
        SelectedCoord = null;
        _coordStore?.Delete(_activeCoordKey);
        RefreshImportPreview();
        RebuildCoordGroups();
        ApplyCoordFilter();

        CoordStatus = string.IsNullOrEmpty(bak)
            ? Res.Format("str.TP.LibClear.Result", n)
            : Res.Format("str.TP.LibClear.ResultBackedUp", n, Path.GetFileName(bak));
        _log.Info($"Coord library cleared: {n} entries, backup={(string.IsNullOrEmpty(bak) ? "(none)" : bak)}");
    }

    // ── Teleport ────────────────────────────────────────────────────────

    /// <summary>Teleport to the selected entry, refusing a cross-map jump.</summary>
    [RelayCommand]
    private Task TeleportToSelectedCoordAsync() => TeleportToCoordRowAsync(force: false);

    /// <summary>Teleport to the selected entry ignoring the map guard.</summary>
    [RelayCommand]
    private Task ForceTeleportToSelectedCoordAsync() => TeleportToCoordRowAsync(force: true);

    /// <summary>
    /// Read where the player is now: before a jump, so the map guard compares against reality
    /// rather than the last poll; after one, so the pose card and the library's distances are
    /// of the new place with the poll off too. Cheap, and safe to call from any explicit user action. Leaves
    /// <see cref="PoseMap"/> untouched when the DLL cannot answer, so the guard
    /// degrades to "last known" instead of to "no map at all".
    /// </summary>
    private async Task RefreshCurrentMapAsync()
    {
        try
        {
            var p = await _dump.TeleportGetPoseAsync();
            if (p.Code == TeleportCodes.Ok) ApplyPoseAndMovement(p);
        }
        catch (Exception ex)
        {
            _log.Warn($"Coordinate library: could not refresh the current map: {ex.Message}");
        }
    }

    private async Task TeleportToCoordRowAsync(bool force)
    {
        var row = SelectedCoord;
        if (row == null || !IsConnected) return;
        var e = row.Entry;

        try
        {
            IsBusy = true;
            ClearError();

            // Read the map AT CHECK TIME. PoseMap is only refreshed by the panel's
            // ~2s poll, which the user can switch off (and which does not exist at all
            // for the generated Lua picker) -- so relying on it would let the guard
            // fire on a map you had already left. One extra round-trip on an explicit
            // button press is a fair price for a guard that is actually correct.
            await RefreshCurrentMapAsync();

            // The explicit-coordinate path does NO map check DLL-side (only slot recall
            // returns -7), so the guard has to live here. And the tool cannot LOAD a map:
            // an entry only becomes usable once the game itself is on that map.
            if (!force && !IsOnCurrentMap(e.Map))
            {
                CoordStatus = $"'{e.Label}' was saved on '{e.Map}' but you are on " +
                              $"'{PoseMap}'. Use Force to override — note this cannot " +
                              "load the other map, it only moves you within the current one.";
                return;
            }

            // Tolerance is applied HERE, not stored: the entry keeps the exact floor
            // it was captured on, and only the arrival is lifted.
            var r = await _dump.TeleportRecallExplicitAsync(
                e.X, e.Y, e.Z + CoordZTolerance, e.Pitch, e.Yaw, e.Roll);
            if (r.Code != TeleportCodes.Ok)
            {
                CoordStatus = $"Teleport to '{e.Label}': {TeleportCodes.Describe(r.Code)}";
                return;
            }
            await RefreshCurrentMapAsync();   // [TPCOORD-DIST-STALE-2026-12-30]
            var lift = CoordZTolerance != 0
                ? $" (+{CoordPrecision.Text(CoordZTolerance)} uu Z tolerance)"
                : "";
            CoordStatus = r.Tier == TeleportCodes.TierNotThere ? TeleportCodes.NotThereText($"'{e.Label}'")
                : r.Tier == 2
                ? $"Teleported to '{e.Label}'{lift} (raw write — the game may snap back)."
                : $"Teleported to '{e.Label}'{lift}.";
        }
        catch (Exception ex) { SetError(ex); _log.Error("Coord library teleport failed", ex); }
        finally { IsBusy = false; }
    }

    /// <summary>Copy the selected entry's coordinates into the "TP to coords" fields.</summary>
    [RelayCommand]
    private void SendCoordToFields()
    {
        var row = SelectedCoord;
        if (row == null) return;
        var e = row.Entry;
        CoordX = e.X; CoordY = e.Y; CoordZ = e.Z;
        CoordPitch = e.Pitch; CoordYaw = e.Yaw; CoordRoll = e.Roll;
        CoordSetRotation = true;
        CoordStatus = $"'{e.Label}' copied into the coordinate fields.";
    }

    // ── CSV round-trip — spec §5 ────────────────────────────────────────

    /// <summary>Pending import, held between stage 1 (parse + preview) and stage 2
    /// (commit). Null when no import is awaiting confirmation.</summary>
    private List<CoordEntry>? _pendingImport;
    private List<CoordChange>? _pendingChanges;
    private CoordCsvParseResult? _pendingParsed;   // what the preview is written from, again after each library edit
    private string _pendingSource = "";

    /// <summary>Z tolerance carried by a pending LUA import (the CSV has none), applied
    /// only when the import is committed.</summary>
    private double? _pendingImportZTolerance;

    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(HasPendingCoordImport))]
    private string _coordImportPreview = "";

    /// <summary>Replace (delete anything not in the file) vs merge (add + update only).</summary>
    [ObservableProperty] private bool _coordImportReplace;
    partial void OnCoordImportReplaceChanged(bool value) => RefreshImportPreview();

    /// <summary>Apply commits the diff the preview shows, so both are made again whenever the library or the Replace
    /// choice changes under them.</summary>
    private void RefreshImportPreview()
    {
        if (_pendingImport != null && _pendingParsed != null) BuildImportPreview(_pendingParsed, _pendingSource);
    }

    public bool HasPendingCoordImport => _pendingImport != null;

    /// <summary>Export the WHOLE library — never the filtered grid. A user who filters
    /// to one map, exports, then re-imports with Replace would otherwise lose
    /// everything else.</summary>
    [RelayCommand]
    private async Task ExportCoordCsvAsync()
    {
        if (_coordAll.Count == 0)
        {
            CoordStatus = "Nothing to export — the library is empty.";
            return;
        }
        try
        {
            var name = string.IsNullOrEmpty(_activeCoordKey) ? "teleport-coords" : _activeCoordKey;
            var path = await _platform.ShowSaveFileDialogAsync($"{name}.csv", Res.Get("str.TP.LibCsvFileType"), ".csv");
            if (string.IsNullOrEmpty(path)) return;
            CoordCsvCodec.WriteFile(path!, _coordAll);
            CoordStatus = $"Exported {_coordAll.Count} entr{(_coordAll.Count == 1 ? "y" : "ies")} to {path}.";
        }
        catch (Exception ex) { SetError(ex); _log.Error("Coord CSV export failed", ex); }
    }

    /// <summary>Write a header + three illustrative rows, for starting from scratch.</summary>
    [RelayCommand]
    private async Task ExportCoordCsvTemplateAsync()
    {
        try
        {
            var path = await _platform.ShowSaveFileDialogAsync(
                "teleport-coords-template.csv", Res.Get("str.TP.LibCsvFileType"), ".csv");
            if (string.IsNullOrEmpty(path)) return;
            File.WriteAllText(path!, CoordCsvCodec.SampleTemplate(),
                new UTF8Encoding(encoderShouldEmitUTF8Identifier: true));
            CoordStatus = $"Wrote a sample CSV to {path}.";
        }
        catch (Exception ex) { SetError(ex); _log.Error("Coord CSV template failed", ex); }
    }

    /// <summary>
    /// Stage 1 of the import: parse the file and show what WOULD change. Nothing is
    /// written. This is the only defence against the corruptions we cannot detect —
    /// Excel silently coerces "1-2" to a date and "0012" to "12" and writes back the
    /// displayed text, producing perfectly valid CSV.
    /// </summary>
    [RelayCommand]
    private async Task PreviewCoordCsvImportAsync()
    {
        try
        {
            var path = await _platform.ShowOpenFileDialogAsync(Res.Get("str.TP.LibCsvFileType"), ".csv");
            if (string.IsNullOrEmpty(path)) return;

            var parsed = CoordCsvCodec.ParseFile(path!);
            BuildImportPreview(parsed, System.IO.Path.GetFileName(path!));
        }
        catch (Exception ex) { SetError(ex); _log.Error("Coord CSV preview failed", ex); }
    }

    /// <summary>Shared by the CSV importer and the Lua importer.</summary>
    internal void BuildImportPreview(CoordCsvParseResult parsed, string sourceName)
    {
        if (!parsed.HasEntries)
        {
            _pendingImport = null;
            _pendingChanges = null;
            CoordImportPreview = parsed.Issues.Count > 0
                ? $"Nothing importable from {sourceName}:\n" + FormatIssues(parsed.Issues)
                : $"Nothing importable from {sourceName}.";
            OnPropertyChanged(nameof(HasPendingCoordImport));
            return;
        }

        (_pendingParsed, _pendingSource) = (parsed, sourceName);
        _pendingImportZTolerance = parsed.ZTolerance;
        var changes = CoordCsvCodec.Diff(_coordAll, parsed.Entries, CoordImportReplace);
        _pendingImport = parsed.Entries;
        _pendingChanges = changes;

        var sb = new StringBuilder();
        sb.Append($"{sourceName}: {parsed.Entries.Count} row(s) read");
        if (parsed.Delimiter != ',') sb.Append($" (delimiter '{parsed.Delimiter}')");
        sb.Append(" — ").Append(CoordCsvCodec.SummarizeDiff(changes)).Append('.');

        var changed = changes.Where(c => c.Kind == CoordChangeKind.Changed).Take(20).ToList();
        if (changed.Count > 0)
        {
            sb.Append("\nChanges:");
            foreach (var c in changed)
                sb.Append($"\n  {c.Label}: {string.Join("; ", c.FieldDiffs.Take(4))}");
            int more = changes.Count(c => c.Kind == CoordChangeKind.Changed) - changed.Count;
            if (more > 0) sb.Append($"\n  …and {more} more changed.");
        }
        if (parsed.Issues.Count > 0)
            sb.Append("\nSkipped / adjusted:\n").Append(FormatIssues(parsed.Issues));

        // Say so up front when Apply can only be refused.
        if (_coordStore != null && _activeCoordKey.Length == 0)
            sb.Append("\n\"Apply import\" is unavailable: ").Append(_coordUnusableModule.Length > 0
                ? "the coordinate library cannot be used for this game -- see the status line."
                : "connect to a game first -- entries are kept per game.");
        else
            sb.Append("\nPress \"Apply import\" to commit (a .preimport.bak is written first).");
        CoordImportPreview = sb.ToString();
        OnPropertyChanged(nameof(HasPendingCoordImport));
    }

    private static string FormatIssues(IReadOnlyList<CoordCsvIssue> issues)
    {
        var shown = issues.Take(15).Select(i => "  " + i);
        var text = string.Join("\n", shown);
        return issues.Count > 15 ? text + $"\n  …and {issues.Count - 15} more." : text;
    }

    /// <summary>Stage 2: commit the previewed import.</summary>
    [RelayCommand]
    private void ApplyCoordImport()
    {
        if (_pendingImport == null || _pendingChanges == null) return;
        // [PATH-UI-LEGACY-QMARK] Refused while the library cannot be written. The preview cannot outlive
        // the fix: the reconnect it needs drops it (LoadCoordLibraryForGame), so it is previewed again after.
        if (CoordLibraryRefused()) return;

        var bak = _coordStore?.SavePreImportBackup(_activeCoordKey, CurrentCoordFile()) ?? "";

        if (CoordImportReplace)
        {
            _coordAll.Clear();
            foreach (var e in _pendingImport)
            {
                // Replace mode starts from an empty list, so a duplicate can only come
                // from WITHIN the imported file — which is exactly the Excel case.
                if (string.IsNullOrEmpty(e.Uid) ||
                    _coordAll.Any(x => string.Equals(x.Uid, e.Uid, StringComparison.Ordinal)))
                {
                    e.Uid = UniqueUid();
                }
                _coordAll.Add(e);
            }
        }
        else
        {
            foreach (var change in _pendingChanges)
            {
                switch (change.Kind)
                {
                    case CoordChangeKind.Added:
                        var add = change.Incoming!;
                        if (string.IsNullOrEmpty(add.Uid) ||
                            _coordAll.Any(x => string.Equals(x.Uid, add.Uid, StringComparison.Ordinal)))
                        {
                            add.Uid = UniqueUid();
                        }
                        _coordAll.Add(add);
                        break;
                    case CoordChangeKind.Changed:
                        var target = change.Existing!;
                        var src = change.Incoming!;
                        target.Label = src.Label; target.Group = src.Group; target.Map = src.Map;
                        target.X = src.X; target.Y = src.Y; target.Z = src.Z;
                        target.Pitch = src.Pitch; target.Yaw = src.Yaw; target.Roll = src.Roll;
                        break;
                }
            }
        }

        int n = _pendingImport.Count;
        _pendingImport = null;
        _pendingChanges = null;
        CoordImportPreview = "";
        if (_pendingImportZTolerance.HasValue)
        {
            CoordZTolerance = _pendingImportZTolerance.Value;
            _pendingImportZTolerance = null;
        }
        SelectedCoord = null;
        PersistCoordLibrary();
        RebuildCoordGroups();
        ApplyCoordFilter();
        OnPropertyChanged(nameof(HasPendingCoordImport));
        CoordStatus = string.IsNullOrEmpty(bak)
            ? $"Imported {n} entr{(n == 1 ? "y" : "ies")}."
            : $"Imported {n} entr{(n == 1 ? "y" : "ies")}. Previous library backed up to " +
              $"{System.IO.Path.GetFileName(bak)}.";
        CoordLibraryExpanded = true;
    }

    /// <summary>Discard a previewed import without touching anything.</summary>
    [RelayCommand]
    private void CancelCoordImport()
    {
        _pendingImport = null;
        _pendingChanges = null;
        CoordImportPreview = "";
        OnPropertyChanged(nameof(HasPendingCoordImport));
        CoordStatus = "Import cancelled — nothing was changed.";
    }

    // ── CE Lua export — spec §4 / §6 ────────────────────────────────────

    /// <summary>
    /// Emit the library as a self-contained AA script (fenced data block + picker
    /// form) and deliver it: AOBMaker push when connected, else the paste-able CE
    /// memory-record XML on the clipboard.
    ///
    /// Exports the WHOLE library, never the filtered grid — the script has its own
    /// filter, so exporting a subset would only lose data silently.
    /// </summary>
    [RelayCommand]
    private async Task ExportCoordLuaAsync()
    {
        if (_coordAll.Count == 0)
        {
            CoordStatus = "Nothing to export — the library is empty.";
            return;
        }
        try
        {
            ClearError();
            var script = CoordLibraryScriptGenerator.Generate(
                _coordAll, CoordLibraryScriptGenerator.Flavour.Dll, CoordZTolerance, out var folded);

            var notes = new StringBuilder();
            notes.Append(FoldedGroupsNote(folded));
            if (_coordAll.Count > Constants.CoordLibraryExportWarnCount)
            {
                notes.Append($" {_coordAll.Count} entries makes a large script — CE's AA " +
                             "editor gets sluggish well before the pipe does.");
            }

            bool available = _aobMaker != null && await _aobMaker.CheckAvailabilityAsync();
            if (available) await PushGameThreadReminderAsync(await CeAddOnce.StartAsync(_aobMaker!));
            // A plain create: the entries change under one record name, so an earlier picker must not stand in for this one.
            if (available && await _aobMaker!.CreateAAScriptAsync(
                    CoordLibraryScriptGenerator.RecordDescription, script,
                    autoActivate: false, group: CeGroupDll))
            {
                CoordStatus = $"Pushed {_coordAll.Count} entries to Cheat Engine via AOBMaker — " +
                              "enable the record in-game to open the picker." + notes;
                _log.Info($"Coordinate library -> CE via AOBMaker ({_coordAll.Count} entries)");
                return;
            }

            if (!await Helpers.ClipboardDelivery.TryAsync(_platform,
                    CheatTableBuilder.WrapAaScriptXml(
                        CoordLibraryScriptGenerator.RecordDescription, script)))
            {
                // The claim this replaces also carried _coordAll.Count -- a count taken
                // from the REQUEST, so it read "N entries" over a clipboard that took none.
                CoordStatus = Helpers.ClipboardDelivery.FailureText("the coordinate-library record");
                _log.Warn($"Coordinate library ({_coordAll.Count} entries) reached neither CE " +
                          "nor the clipboard");
                return;
            }
            CoordStatus = (available
                ? "AOBMaker refused the push — copied the record as CE XML instead. "
                : "AOBMaker not connected — copied the record as CE XML to the clipboard. ")
                + "Paste into Cheat Engine's address list (right-click → Paste), then enable it."
                + notes;
        }
        catch (Exception ex) { SetError(ex); _log.Error("Coord Lua export failed", ex); }
    }

    /// <summary>
    /// What the picker's radio buttons could not fit, as a status-line clause.
    ///
    /// <para>Every export shares one generator and one <c>folded</c> out-parameter; an
    /// export path that discards the list (<c>out _</c>) hands the user a script whose
    /// picker silently omits a group's radio button, with no hint that anything was
    /// dropped. Shared rather than copied, so the wording cannot drift
    /// between paths.</para>
    ///
    /// <para>Returns "" when nothing folded, so callers can append it unconditionally —
    /// the shape <see cref="Core.PartialResultNotice"/> uses for the same reason.</para>
    /// </summary>
    internal static string FoldedGroupsNote(IReadOnlyList<string> folded)
        => folded is null || folded.Count == 0
            ? ""
            : $" {folded.Count} group(s) had no radio button " +
              $"({string.Join(", ", folded.Take(3))}" +
              (folded.Count > 3 ? ", …" : "") +
              ") — those entries are still listed under All and match the filter box.";

    /// <summary>Where the user pastes a whole generated AA script. Only our own
    /// fenced region is parsed — the surrounding Lua is ignored, never evaluated.</summary>
    [ObservableProperty] private string _coordLuaPasteText = "";

    /// <summary>
    /// Stage 1 of the Lua re-import: paste a previously generated AA script and
    /// see what it WOULD change. Shares the CSV preview/commit path, so both formats
    /// get the same per-line diagnostics, cell-level diff and .preimport.bak.
    /// </summary>
    [RelayCommand]
    private void PreviewCoordLuaImport()
    {
        try
        {
            if (string.IsNullOrWhiteSpace(CoordLuaPasteText))
            {
                CoordStatus = "Paste a generated script into the box first.";
                return;
            }
            BuildImportPreview(CoordLuaParser.Parse(CoordLuaPasteText), "pasted script");
            CoordLibraryExpanded = true;
        }
        catch (Exception ex) { SetError(ex); _log.Error("Coord Lua import preview failed", ex); }
    }

    /// <summary>Same, but from a .lua / .CT file on disk.</summary>
    [RelayCommand]
    private async Task PreviewCoordLuaFileImportAsync()
    {
        try
        {
            var path = await _platform.ShowOpenFileDialogAsync(Res.Get("str.TP.LibLuaFileType"), ".lua");
            if (string.IsNullOrEmpty(path)) return;
            BuildImportPreview(CoordLuaParser.Parse(File.ReadAllText(path!)),
                               System.IO.Path.GetFileName(path!));
            CoordLibraryExpanded = true;
        }
        catch (Exception ex) { SetError(ex); _log.Error("Coord Lua file import failed", ex); }
    }

    /// <summary>
    /// Emit the NO-DLL flavour: the same data block and picker, but teleport is a raw
    /// write through the standalone trainer's baked offsets.
    ///
    /// <b>Gated on AOBMaker with NO clipboard/disk fallback — by design</b>, matching
    /// <see cref="ExportTrainerCommand"/>. The reason is specific to this flavour: the
    /// emitted script calls <c>UE5T_pawn</c> / <c>UE5T_deref</c> / <c>UE5T_wrv</c> and
    /// reads <c>UE5T.rootOff</c>, all of which are defined by the standalone trainer's
    /// "Setup" record — which itself can only be delivered by an AOBMaker push. Handing
    /// the user a clipboard blob with no way to obtain its dependencies would produce a
    /// record that can never work, and whose failure ("attempt to call a nil value")
    /// looks like a bug in the script rather than a missing prerequisite.
    ///
    /// The DLL flavour keeps its clipboard fallback because it depends only on
    /// UE5Dumper.dll being injected, which the user can arrange independently.
    /// </summary>
    [RelayCommand]
    private async Task ExportCoordLuaNoDllAsync()
    {
        if (_coordAll.Count == 0)
        {
            CoordStatus = "Nothing to export — the library is empty.";
            return;
        }
        if (_aobMaker == null || !_aobMaker.IsAvailable)
        {
            // [W1-PIPEBUSY-STATUS] The remedy clause comes from the bridge's last failure: "start CE" is wrong for a busy pipe.
            CoordStatus = AobMakerUnavailable.Text(_aobMaker) + ". Cannot push the no-DLL picker into CE: " +
                          "it needs the standalone trainer's Setup record, which only AOBMaker can " +
                          "deliver, so there is deliberately no clipboard fallback for this one. " +
                          "Use 'Push to CE' (the DLL flavour) instead.";
            return;
        }
        try
        {
            ClearError();
            var script = CoordLibraryScriptGenerator.Generate(
                _coordAll, CoordLibraryScriptGenerator.Flavour.NoDll, CoordZTolerance, out var folded);

            // [COORDPICK-OVERSIZE-REASON] The detailed call, for the reason a refused push carries: a library over
            // AOBMaker's message limit is refused before a byte is sent, which the bool call reports as a dropped pipe.
            var pushed = await _aobMaker.CreateAAScriptDetailedAsync(
                CoordLibraryScriptGenerator.NoDllRecordDescription, script,
                autoActivate: false, group: CeGroupTrainer);
            bool sent = pushed.Created;
            // Gated on the bridge, not on this panel's flag, so the flag may already say "down": a plain set would
            // raise nothing then, and the toolbar chip would keep what it had. [PROPSEARCH-FREEZE-STALE-AOBMAKER]
            ApplyAobMakerProbe(_aobMaker.IsAvailable);

            CoordStatus = sent
                ? $"Pushed the no-DLL picker ({_coordAll.Count} entries) to Cheat Engine. " +
                  "Enable 'UE5 Trainer: Setup' first — this flavour uses its baked offsets, " +
                  "has no map guard, and goes stale when the game is patched."
                  + FoldedGroupsNote(folded)
                : pushed.TimedOut
                    ? CoordNoDllTimedOutText
                : pushed.Message is { } why
                    ? CoordNoDllNotAddedText(why)
                : _aobMaker.IsAvailable   // a reply arrived; only a connect that failed leaves the bridge unavailable
                    ? CoordNoDllRefusedNoReasonText
                    : CoordNoDllNotReachedText(AobMakerUnavailable.Text(_aobMaker));
            if (sent)
                _log.Info($"Coordinate library (no-DLL) -> CE via AOBMaker ({_coordAll.Count} entries)");
        }
        catch (Exception ex) { SetError(ex); _log.Error("Coord Lua (no-DLL) export failed", ex); }
    }

    /// <summary>Save the same script to a .lua file, for users who prefer a file.</summary>
    [RelayCommand]
    private async Task SaveCoordLuaAsync()
    {
        if (_coordAll.Count == 0)
        {
            CoordStatus = "Nothing to export — the library is empty.";
            return;
        }
        try
        {
            var name = string.IsNullOrEmpty(_activeCoordKey) ? "teleport-coords" : _activeCoordKey;
            var path = await _platform.ShowSaveFileDialogAsync($"{name}.lua", Res.Get("str.TP.LibLuaFileType"), ".lua");
            if (string.IsNullOrEmpty(path)) return;
            var script = CoordLibraryScriptGenerator.Generate(
                _coordAll, CoordLibraryScriptGenerator.Flavour.Dll, CoordZTolerance, out var folded);
            File.WriteAllText(path!, script, new UTF8Encoding(false));
            CoordStatus = $"Wrote {_coordAll.Count} entries to {path}." + FoldedGroupsNote(folded);
        }
        catch (Exception ex) { SetError(ex); _log.Error("Coord Lua save failed", ex); }
    }

    // ── Force mouse cursor on/off (shared with Lua via set_mouse_cursor) ─

    /// <summary>Map the DLL tri-state (1=on, 0=off, -1=unknown) onto the badge.</summary>
    private void ApplyMouseCursorState(int state)
        => (MouseCursorState, MouseCursorBadgeColor) = state switch
        {
            1 => ("ON",      "#4EC9B0"),
            0 => ("OFF",     "#999999"),
            _ => ("Unknown", "#888888"),
        };

    [RelayCommand]
    private Task ForceCursorOnAsync()  => ForceCursorAsync(show: true);

    [RelayCommand]
    private Task ForceCursorOffAsync() => ForceCursorAsync(show: false);

    /// <summary>↻ — re-read and display the live bShowMouseCursor state.</summary>
    [RelayCommand]
    private async Task RefreshCursorAsync()
    {
        if (!IsConnected) return;
        try
        {
            IsBusy = true;
            ClearError();
            var state = await _dump.GetMouseCursorAsync();
            ApplyMouseCursorState(state);
            StatusText = state switch
            {
                1 => "Mouse cursor is ON.",
                0 => "Mouse cursor is OFF.",
                _ => "Cursor state unknown — enter gameplay so a PlayerController spawns.",
            };
        }
        catch (Exception ex)
        {
            ApplyMouseCursorState(-1);
            SetError(ex);
            _log.Error("Teleport RefreshCursor failed", ex);
        }
        finally { IsBusy = false; }
    }

    private async Task ForceCursorAsync(bool show)
    {
        if (!IsConnected) return;
        var want = show ? "ON" : "OFF";
        try
        {
            IsBusy = true;
            ClearError();
            var state = await _dump.SetMouseCursorAsync(show);
            ApplyMouseCursorState(state);
            StatusText = state switch
            {
                1 when show  => "✓ Mouse cursor forced ON.",
                0 when !show => "✓ Mouse cursor forced OFF.",
                -1 => $"Force cursor {want}: no live PlayerController / unresolved " +
                      "(enter gameplay first).",
                _  => $"⚠ Force cursor {want}: state is now {(state == 1 ? "ON" : "OFF")} " +
                      "— the game may re-set it each frame.",
            };
        }
        catch (Exception ex)
        {
            SetError(ex);
            StatusText = $"Force cursor {want} failed: {ex.Message}";
            _log.Error($"Teleport ForceCursor({want}) failed", ex);
        }
        finally { IsBusy = false; }
    }

    // ── Marker global hotkeys (user-set via key capture) ────────────────

    private void LoadAndRegisterHotkeys()
    {
        if (_hotkeyStore == null || _globalHotkeys == null) return;
        var saved = _hotkeyStore.Load();
        var failed = new List<string>();
        foreach (var row in AllHotkeyRows)
        {
            if (!saved.TryGetValue(row.ActionId, out var b)) continue;
            // Always show the saved combo so the user knows what was bound, even
            // when registration fails — otherwise a hotkey silently goes dead and
            // the row looks unbound.
            row.Label = b.Label;
            // Retained whether or not it registers below: every re-bind or clear rewrites the file from _bindings,
            // so a combo left out of it would be erased by the first one, and the experimental gate re-registers
            // only what it holds.
            _bindings[row.ActionId] = b;

            // Experimental-feature hotkeys stay UNregistered until the experimental
            // gate is enabled (their card is hidden anyway); enabling it later
            // registers them (see RegisterExperimentalHotkeys).
            if (s_experimentalHotkeyIds.Contains(row.ActionId) && !ExperimentalEnabled)
                continue;

            if (RegisterMarkerHotkey(row.ActionId, b))
            {
                row.Conflicted = false;
            }
            else
            {
                // Combo taken by another app this session. Keep it persisted (it
                // may be free next launch) and flag the row instead of dropping it.
                row.Conflicted = true;
                failed.Add($"{row.DisplayName} ({b.Label})");
            }
        }
        UpdateHotkeyWarning(failed);
    }

    /// <summary>Build (or clear) the top conflict banner from the list of rows
    /// whose saved combo could not be registered.</summary>
    private void UpdateHotkeyWarning(List<string> failed)
    {
        HotkeyWarning = failed.Count == 0
            ? ""
            : $"⚠ {failed.Count} hotkey(s) couldn't be bound — held by another app: " +
              $"{string.Join(", ", failed)}. Free the combo and reconnect, or re-bind below.";
    }

    /// <summary>[EXPOFF-TEARDOWN] The experimental teardown last started -- an untick's, or a connect's with the features
    /// off -- so a test can await it. Production never awaits it.</summary>
    internal Task ExperimentalTeardown { get; private set; } = Task.CompletedTask;

    /// <summary>[EXPOFF-TEARDOWN] Moved by every gate change, so an untick's teardown that is still running when the box
    /// is ticked again leaves the hotkeys registered: they are wanted again. A teardown pays what the gate owes only
    /// while this has not moved, so it never pays for a later untick it did not serve.</summary>
    private int _hotkeyReleaseGen;

    /// <summary>[EXPOFF-TEARDOWN] Moved by every connect, so only the last connect's teardown runs: the main window calls
    /// <see cref="SetConnected"/> twice for one connect (its pipe's state handler, then the finished scan), and the
    /// later prime reads the DLL again.</summary>
    private int _connectTeardownGen;

    /// <summary>Experimental gate flipped (System-tab checkbox). Refresh the gated
    /// card visibility and (dis)engage the experimental-feature hotkeys. On disable
    /// we FIRST force the features off (user choice) so a live cursor-lock/flight is
    /// never stranded with its card + emergency hotkey removed.</summary>
    private void OnExperimentalGateChanged(object? sender, EventArgs e)
    {
        // gate.Changed always fires on the UI thread (System-tab checkbox / tab-open
        // Lock), so act synchronously — same pattern as MainWindowViewModel.
        OnPropertyChanged(nameof(ExperimentalEnabled));
        OnPropertyChanged(nameof(ShowExperimentalHotkeys));
        _hotkeyReleaseGen++;

        if (ExperimentalEnabled)
        {
            RegisterExperimentalHotkeys();
        }
        else
        {
            // The Coordinate Library holds no live game-side state, so there is
            // nothing to force off -- but an un-applied import preview must not
            // survive behind a hidden card, where the user can neither see it nor
            // cancel it. The library itself stays on disk; only the pending diff goes.
            if (HasPendingCoordImport) CancelCoordImportCommand.Execute(null);
            ExperimentalTeardown = TearDownOnUntickAsync(_hotkeyReleaseGen);
        }
    }

    /// <summary>[EXPOFF-TEARDOWN] The untick's teardown: the box unticks while connected, and what the features run
    /// goes off at once. Connected, the features are forced OFF
    /// before their hotkeys go, so the game cannot stay cursor-locked, flying or held behind hidden cards. Disconnected,
    /// nothing reaches the DLL, and the gate keeps the untick owed: the next connect pays it from the DLL's own state
    /// (<see cref="TearDownAfterConnectPrimeAsync"/>), as the DLL's last-client teardown does not end these.</summary>
    private async Task TearDownOnUntickAsync(int gen)
    {
        try
        {
            if (IsConnected)
            {
                // A connect's prime may still be reading the DLL, and until it lands the cards hold what the disconnect
                // reset: what it then found running would stay on. It is quiet and catches its own failures.
                await ConnectPrime;
                await ExperimentalCommandsInFlightAsync();
                // Ticked again while this waited: the cards are back, and show what runs.
                if (ExperimentalEnabled) return;
                bool done = await TurnOffRunningExperimentalAsync();
                // Keep Foreground last: an untick is a click in the UI, so the game is unfocused, and a game that idles
                // then could not run the un-hide and collision restore above, which need its game thread.
                // Unconditionally: the badge can read Unknown over a hook that holds, and OFF is idempotent -- so its
                // answer is all this teardown needs to know of it.
                done &= await ForceForegroundLockAsync(wantOn: false);
                if (done) PayOwedTeardown(gen);
            }
        }
        catch (Exception ex) { _log.Error("Teleport experimental teardown failed", ex); }
        // The keys go last, once every OFF above has been answered, so none is given back while what it drives may
        // still run. A key pressed meanwhile does nothing: OnMarkerHotkeyPressed drops one while the gate is off.
        if (gen == _hotkeyReleaseGen) UnregisterExperimentalHotkeys();
    }

    /// <summary>[EXPOFF-TEARDOWN] A connect that owes an untick's teardown -- the box unticked while disconnected, or a
    /// teardown cut short or left unpaid, even before a restart -- once its prime has read the DLL: whatever of theirs
    /// the DLL still runs runs behind hidden cards, so it is turned off. Not when a later connect primes again, when
    /// the connection went, or when the box was ticked meanwhile: with the features on, the cards show what
    /// runs.</summary>
    private async Task TearDownAfterConnectPrimeAsync(Task prime, int gen)
    {
        try
        {
            await prime;
            await ExperimentalCommandsInFlightAsync();
            if (gen != _connectTeardownGen || !IsConnected || ExperimentalEnabled) return;
            int gateGen = _hotkeyReleaseGen;
            bool done = _foregroundKnown;
            done &= await TurnOffRunningExperimentalAsync();
            // Keep Foreground last, for the untick's reason. Only when the prime read it ON: an OFF at every such
            // connect would cost a round trip and stamp over its "Connected", and a read that failed keeps its honest
            // Unknown -- and leaves the untick owed, as the hook may hold behind it.
            if (_foregroundLockOn) done &= await ForceForegroundLockAsync(wantOn: false);
            if (done && gen == _connectTeardownGen) PayOwedTeardown(gateGen);
        }
        catch (Exception ex) { _log.Error("Teleport connect-time experimental teardown failed", ex); }
    }

    /// <summary>[EXPOFF-ROUND3-PAUSED] Waits for every experimental ON or OFF the DLL has not answered yet: a card says
    /// its feature runs once the answer is in, so a teardown that read the cards before it would leave an ON running.
    /// None starts meanwhile: the cards are hidden and their hotkeys dropped while the gate is off.</summary>
    private async Task ExperimentalCommandsInFlightAsync()
    {
        CommunityToolkit.Mvvm.Input.IAsyncRelayCommand[] commands =
        [
            ApplyFlyCommand, ResetFlyCommand, ApplySeeThroughCommand, ResetSeeThroughCommand,
            HoldStealthCommand, ResetStealthCommand, ForceForegroundLockOnCommand, ForceForegroundLockOffCommand,
        ];
        foreach (var command in commands)
        {
            // Each command reports its own failure; here only its end counts.
            if (command.ExecutionTask is { } running)
                await running.ConfigureAwait(ConfigureAwaitOptions.ContinueOnCapturedContext | ConfigureAwaitOptions.SuppressThrowing);
        }
    }

    /// <summary>[EXPOFF-ROUND3-PAUSED] A teardown knew what ran and every OFF it sent landed (its caller decides that):
    /// what the gate owes is paid, so a later connect leaves alone what a CE record runs. Not when the connection went
    /// meanwhile, nor after a gate change since the teardown began (that untick has a teardown of its own). An OFF that
    /// failed is not enough to tell the two orders apart -- the pipe faults its pending requests before it raises the
    /// disconnect, so IsConnected can still read true -- which is why the caller counts the answers.</summary>
    private void PayOwedTeardown(int gateGen)
    {
        if (IsConnected && gateGen == _hotkeyReleaseGen && _experimentalGate != null)
            _experimentalGate.TeardownOwed = false;
    }

    /// <summary>[EXPOFF-TEARDOWN] Fly, See-through and a Stealth hold, each only when the last reading says it runs
    /// (Fly's is the DLL's own flag, which a no-pawn badge does not show; Stealth's is the card's own armed hold, which
    /// its badge does not always show). One at a time: each command sets IsBusy and the status line, and the pipe
    /// serves them in order anyway.</summary>
    /// <returns>Whether those readings were replies and every OFF sent landed: what a teardown needs of these three to
    /// pay its debt. A reading that failed decides nothing, so it sends nothing for that feature and leaves the debt
    /// to the next connect's prime.</returns>
    private async Task<bool> TurnOffRunningExperimentalAsync()
    {
        bool done = _flyKnown && _seeThroughKnown && _stealthKnown;
        if (_flyActive) done &= await TurnFlyOffAsync();
        if (_seeThroughActive) done &= await TurnSeeThroughOffAsync();
        // Release the card's Solide stealth-meter hold too, holding or armed — its card is about to be
        // hidden (IsVisible=ExperimentalEnabled), so a live re-assert worker would
        // otherwise keep writing game memory with no visible way to stop it.
        if (_stealthArmed) done &= await ReleaseStealthAsync();
        return done;
    }

    /// <summary>Register the saved combos for the experimental-feature hotkeys.
    /// Called when the gate turns on. No-op for rows without a saved binding.</summary>
    private void RegisterExperimentalHotkeys()
    {
        if (_globalHotkeys == null) return;
        var failed = new List<string>();
        foreach (var row in ExperimentalHotkeyRows)
        {
            if (_markerHotkeys.ContainsKey(row.ActionId)) continue;      // already live
            if (!_bindings.TryGetValue(row.ActionId, out var b)) continue; // unbound
            row.Label = b.Label;
            if (RegisterMarkerHotkey(row.ActionId, b)) row.Conflicted = false;
            else { row.Conflicted = true; failed.Add($"{row.DisplayName} ({b.Label})"); }
        }
        RecomputeHotkeyWarning();
    }

    /// <summary>Try the saved combos another program held once more, on a connect: the banner says to free the combo
    /// and reconnect. A row the experimental gate keeps unregistered is not flagged, so it is not tried here.</summary>
    private void RetryRefusedHotkeys()
    {
        bool any = false;
        foreach (var row in AllHotkeyRows)
        {
            if (!row.Conflicted || !_bindings.TryGetValue(row.ActionId, out var b)) continue;
            if (!RegisterMarkerHotkey(row.ActionId, b)) continue;
            row.Conflicted = false;
            any = true;
        }
        if (any) RecomputeHotkeyWarning();
    }

    /// <summary>Release the experimental-feature hotkey registrations (gate off).
    /// Keeps <see cref="_bindings"/> intact so re-enabling restores the combos.</summary>
    private void UnregisterExperimentalHotkeys()
    {
        foreach (var row in ExperimentalHotkeyRows)
        {
            if (_markerHotkeys.TryGetValue(row.ActionId, out var live))
            {
                live.Registration.Dispose();
                _markerHotkeys.Remove(row.ActionId);
            }
            row.Conflicted = false;
        }
        RecomputeHotkeyWarning();
    }

    /// <summary>Recompute the banner from the current per-row Conflicted flags
    /// (called after a successful re-bind or a clear).</summary>
    private void RecomputeHotkeyWarning()
        => UpdateHotkeyWarning(AllHotkeyRows
            .Where(r => r.Conflicted && r.HasBinding)
            .Select(r => $"{r.DisplayName} ({r.Label})")
            .ToList());

    /// <summary>Make <paramref name="b"/> the action's live hotkey. The new combo is claimed while the action's
    /// current registration still holds, and that one is let go only once the claim succeeds: a combo another app or
    /// another row holds must not leave the action with no hotkey at all [HOTKEY-REBIND-DEAD]. The combo the action
    /// already holds is kept as it is, since the OS refuses a combo that is registered, ours included.</summary>
    /// <returns>Whether <paramref name="b"/> is now live; on false the action keeps what it had.</returns>
    private bool RegisterMarkerHotkey(string actionId, TeleportHotkeyBinding b)
    {
        if (_globalHotkeys == null) return false;
        bool hadLive = _markerHotkeys.TryGetValue(actionId, out var old);
        if (hadLive && old.Binding == b) return true;
        var reg = _globalHotkeys.RegisterSpecific(b.WinMods, b.Vk, b.Label,
            () => OnMarkerHotkeyPressed(actionId));
        if (reg == null) return false;
        if (hadLive) old.Registration.Dispose();
        _markerHotkeys[actionId] = (reg, b);
        return true;
    }

    private void OnMarkerHotkeyPressed(string actionId)
        => Avalonia.Threading.Dispatcher.UIThread.Post(() => RunHotkeyAction(actionId));

    /// <summary>What a hotkey does, on the UI thread.</summary>
    internal void RunHotkeyAction(string actionId)
    {
        // Belt-and-suspenders: an experimental-feature hotkey must never fire
        // while the gate is off (it's normally unregistered — guard a straggler).
        if (s_experimentalHotkeyIds.Contains(actionId) && !ExperimentalEnabled) return;

        var row = AllHotkeyRows.FirstOrDefault(r => r.ActionId == actionId);
        string what = row?.DisplayName ?? actionId;
        if (!CanOperate)
        {
            // Honest feedback: the hotkey fired but nothing was sent.
            MarkHotkeyFired(what, ran: false);
            return;
        }
        MarkHotkeyFired(what, ran: true);
        // Non-slot actions first (must precede the digit-suffix parse below;
        // "recall_last" also starts with "recall" but has no slot).
        switch (actionId)
        {
            case "recall_last":  _ = RecallLastCommand.ExecuteAsync(null); return;
            case "bugit":        _ = CopyAsBugItGoCommand.ExecuteAsync(null); return;
            case "bugitgo":      _ = RunBugItGoCommand.ExecuteAsync(null); return;
            case "debugcam_on":  _ = ForceDebugCameraOnCommand.ExecuteAsync(null); return;
            case "debugcam_off": _ = ForceDebugCameraOffCommand.ExecuteAsync(null); return;
            case "godmode_on":   _ = ForceGodModeOnCommand.ExecuteAsync(null); return;
            case "godmode_off":  _ = ForceGodModeOffCommand.ExecuteAsync(null); return;
            case "superjump_toggle":
                _ = (_superJumpActive ? ForceSuperJumpOffCommand : ForceSuperJumpOnCommand)
                    .ExecuteAsync(null);
                return;
            case "movespeed_toggle":
                _ = (_moveSpeedActive ? ResetMoveSpeedCommand : ApplyMoveSpeedCommand)
                    .ExecuteAsync(null);
                return;
            case "gravity_toggle":
                _ = (_gravityActive ? ResetGravityCommand : ApplyGravityCommand)
                    .ExecuteAsync(null);
                return;
            case "gravdir_toggle":
                _ = (_gravDirActive ? ResetGravDirCommand : ApplyGravDirCommand)
                    .ExecuteAsync(null);
                return;
            case "fly_toggle":
                _ = (_flyActive ? ResetFlyCommand : ApplyFlyCommand)
                    .ExecuteAsync(null);
                return;
            case "seethrough_toggle":
                _ = (_seeThroughActive ? ResetSeeThroughCommand : ApplySeeThroughCommand)
                    .ExecuteAsync(null);
                return;
            case "pov_get":      _ = GetPovCommand.ExecuteAsync(null); return;
            case "relative":     _ = TeleportRelativeCommand.ExecuteAsync(null); return;
            case "coords":       _ = TeleportToCoordsCommand.ExecuteAsync(null); return;
            case "cursor_on":    _ = ForceCursorOnCommand.ExecuteAsync(null); return;
            case "cursor_off":   _ = ForceCursorOffCommand.ExecuteAsync(null); return;
            case "foreground_on":  _ = ForceForegroundLockOnCommand.ExecuteAsync(null); return;
            case "foreground_off": _ = ForceForegroundLockOffCommand.ExecuteAsync(null); return;
        }
        int slot = actionId[^1] - '0';
        if (actionId.StartsWith("save", StringComparison.Ordinal))
            _ = SaveMarkerCommand.ExecuteAsync(slot);
        else if (actionId.StartsWith("recall", StringComparison.Ordinal))
            _ = RecallMarkerCommand.ExecuteAsync(slot);
    }

    private void MarkHotkeyFired(string what, bool ran)
        => LastHotkeyFired = ran
            ? $"{what} fired @ {DateTime.Now:HH:mm:ss}"
            : $"{what} pressed @ {DateTime.Now:HH:mm:ss} — ignored (not connected)";

    /// <summary>Begin (or cancel) capturing a key combo for a marker hotkey row.
    /// Clicking Set starts capture; clicking again (now labelled Cancel) aborts
    /// and keeps the existing binding. The panel code-behind forwards KeyDown to
    /// <see cref="ApplyCapturedKey"/> while capturing.</summary>
    [RelayCommand]
    private void BeginCapture(TeleportHotkeyRow? row)
    {
        if (row == null || _globalHotkeys == null) return;
        if (CapturingRow == row)        // toggle: clicking "Cancel" aborts
        {
            row.IsCapturing = false;
            CapturingRow = null;
            StatusText = "Hotkey capture cancelled.";
            return;
        }
        if (CapturingRow != null) CapturingRow.IsCapturing = false;
        CapturingRow = row;
        row.IsCapturing = true;
        StatusText = $"Press a key combo for '{row.DisplayName}' (hold Ctrl/Alt/Shift then a key; Esc or Cancel to abort)…";
    }

    /// <summary>Called by the code-behind on KeyDown while a row is capturing.
    /// Returns true when the capture consumed the key (handled).</summary>
    public bool ApplyCapturedKey(Avalonia.Input.Key key, Avalonia.Input.KeyModifiers mods)
    {
        var row = CapturingRow;
        if (row == null) return false;

        if (key == Avalonia.Input.Key.Escape)
        {
            row.IsCapturing = false;
            CapturingRow = null;
            StatusText = "Hotkey capture cancelled.";
            return true;
        }
        if (!HotkeyKeyMap.TryConvert(key, mods, out uint winMods, out uint vk, out string label))
            return false;   // modifier-only / unsupported → keep listening

        row.IsCapturing = false;
        CapturingRow = null;

        var binding = new TeleportHotkeyBinding(winMods, vk);
        if (!RegisterMarkerHotkey(row.ActionId, binding))
        {
            // The row's binding, label and flags stay as they were: a hotkey it had is still registered.
            string kept = _markerHotkeys.ContainsKey(row.ActionId) ? $" '{row.DisplayName}' keeps {row.Label}." : "";
            StatusText = $"'{label}' {HotkeyHolderOf(binding, label)} — pick a different combo.{kept}";
            return true;
        }
        _bindings[row.ActionId] = binding;
        row.Label = label;
        row.Conflicted = false;
        RecomputeHotkeyWarning();
        _hotkeyStore?.Save(_bindings);
        StatusText = $"'{row.DisplayName}' bound to {label}. Keep the game focused and press it.";
        _log.Info($"Teleport: {row.ActionId} hotkey bound to {label}");
        return true;
    }

    /// <summary>Who holds a combo the OS refused, as the refusal says it: one of our own registrations when it is ours,
    /// since "another app" would send the user looking for a program that is not there. The cursor hotkey is known
    /// only by its label, which the ladder names as <see cref="HotkeyKeyMap"/> does.</summary>
    private string HotkeyHolderOf(TeleportHotkeyBinding binding, string label)
    {
        foreach (var (actionId, live) in _markerHotkeys)
        {
            if (live.Binding != binding) continue;
            string name = AllHotkeyRows.FirstOrDefault(r => r.ActionId == actionId)?.DisplayName ?? actionId;
            return $"is already bound to '{name}'";
        }
        if (_cursorHotkey != null && _cursorHotkey.Label == label) return "is the cursor-teleport hotkey";
        return "is already in use by another app";
    }

    [RelayCommand]
    private void ClearHotkey(TeleportHotkeyRow? row)
    {
        if (row == null) return;
        if (_markerHotkeys.TryGetValue(row.ActionId, out var live))
        {
            live.Registration.Dispose();
            _markerHotkeys.Remove(row.ActionId);
        }
        _bindings.Remove(row.ActionId);
        _hotkeyStore?.Save(_bindings);
        row.Label = "";
        row.Conflicted = false;
        row.IsCapturing = false;
        if (CapturingRow == row) CapturingRow = null;
        RecomputeHotkeyWarning();
        StatusText = $"'{row.DisplayName}' hotkey cleared.";
    }

    /// <summary>
    /// Push the game-thread reminder row. Called once per button press, unconditionally.
    ///
    /// <para>Only the plugin may decide that the row is there already. It cannot be inferred from here: the plugin
    /// drops the pipe after every request so a fresh connection means nothing, and the UI outlives CE. With a plugin
    /// that cannot look, a press adds another: a duplicate row
    /// is one click to delete; a missing safety note is not something the user can notice.</para>
    /// </summary>
    private async Task PushGameThreadReminderAsync(CeAddOnce add)
    {
        try
        {
            await add.AddAsync(
                Services.CeInjectScriptGenerator.ReminderDescription,
                Services.CeInjectScriptGenerator.GenerateReminder(),
                Services.CeInjectScriptGenerator.RecordGroup);
        }
        catch (Exception ex)
        {
            // Advisory only: losing it must never fail the records the user asked for.
            _log.Warn($"Game-thread reminder row not pushed: {ex.Message}");
        }
    }

    [RelayCommand]
    private async Task AddActionsToCeAsync()
    {
        try
        {
            ClearError();
            bool available = _aobMaker != null && await _aobMaker.CheckAvailabilityAsync();
            if (!available)
            {
                // [W1-PIPEBUSY-STATUS] busy ≠ "open Cheat Engine" — the remedy comes from the bridge.
                StatusText = AobMakerUnavailable.Text(_aobMaker) + ", or use 'Save .CT' instead.";
                return;
            }
            var add = await CeAddOnce.StartAsync(_aobMaker!);
            await PushGameThreadReminderAsync(add);
            int ok = 0, there = 0;
            async Task AddAsync(string desc, string script)
            {
                var pushed = await add.AddAsync(desc, script, CeGroupDll);
                if (pushed.Skipped) there++;
                else if (pushed.Created) ok++;
            }
            // 17 momentary auto-unticking records: Save 1-3, Recall 1-3, Recall
            // last, BugIt, BugItGo, Cursor, Get POV, Get coords, TP facing dir,
            // TP to coords, Cursor ON, Cursor OFF, Clear all. The directional/
            // coords records bake the current UI field values (distance/horiz/XYZ).
            var specs = new (string Desc, TeleportScriptGenerator.Action Act, int Slot)[]
            {
                ("Teleport: Save marker 1",   TeleportScriptGenerator.Action.Save,     0),
                ("Teleport: Save marker 2",   TeleportScriptGenerator.Action.Save,     1),
                ("Teleport: Save marker 3",   TeleportScriptGenerator.Action.Save,     2),
                ("Teleport: Recall marker 1", TeleportScriptGenerator.Action.Recall,   0),
                ("Teleport: Recall marker 2", TeleportScriptGenerator.Action.Recall,   1),
                ("Teleport: Recall marker 3", TeleportScriptGenerator.Action.Recall,   2),
                ("Teleport: Recall last",     TeleportScriptGenerator.Action.RecallLast, 0),
                ("Teleport: BugIt (store pose)", TeleportScriptGenerator.Action.BugIt,   0),
                ("Teleport: BugItGo (go to stored)", TeleportScriptGenerator.Action.BugItGo, 0),
                ("Teleport: To cursor",       TeleportScriptGenerator.Action.Cursor,   0),
                ("Teleport: Get camera POV",  TeleportScriptGenerator.Action.GetPov,   0),
                ("Teleport: Get current coords", TeleportScriptGenerator.Action.GetPose, 0),
                ("Teleport: TP facing direction", TeleportScriptGenerator.Action.Relative, 0),
                ("Teleport: TP to coordinates", TeleportScriptGenerator.Action.Explicit, 0),
                ("Teleport: Cursor ON",       TeleportScriptGenerator.Action.CursorOn,  0),
                ("Teleport: Cursor OFF",      TeleportScriptGenerator.Action.CursorOff, 0),
                ("Teleport: Clear all markers", TeleportScriptGenerator.Action.ClearAll, 0),
            };
            foreach (var s in specs)
            {
                string script = TeleportScriptGenerator.Generate(
                    s.Act, s.Slot, ZOffset, TraceChannel, FallbackToCenter,
                    RelativeDistance, RelativeHorizontal,
                    CoordX, CoordY, CoordZ, CoordSetRotation,
                    CoordPitch, CoordYaw, CoordRoll);
                await AddAsync(TeleportScriptGenerator.PushedRecordName(
                    s.Act, s.Desc, ZOffset, TraceChannel, FallbackToCenter,
                    RelativeDistance, RelativeHorizontal,
                    CoordX, CoordY, CoordZ, CoordSetRotation,
                    CoordPitch, CoordYaw, CoordRoll), script);
            }
            // Movement-tuning toggles (Laufen) baked at the current slider % —
            // stateful records (tick = apply %, untick = OFF). 100% = OFF.
            // Here and below a name keeps every digit its script keeps: the name is what tells two records apart.
            var moveSpecs = new (string Desc, MovementScriptGenerator.Knob Knob, double Percent)[]
            {
                ($"Movement: Move Speed ({TeleportScriptGenerator.Num(MoveSpeedMultiplier * 100)}%)",
                    MovementScriptGenerator.Knob.WalkSpeed, MoveSpeedMultiplier * 100),
                ($"Movement: Gravity ({TeleportScriptGenerator.Num(GravityMultiplier * 100)}%)",
                    MovementScriptGenerator.Knob.Gravity, GravityMultiplier * 100),
                ($"Movement: Super Jump ({TeleportScriptGenerator.Num(SuperJumpHeightMultiplier * 100)}% height)",
                    MovementScriptGenerator.Knob.Jump, SuperJumpHeightMultiplier * 100),
            };
            foreach (var s in moveSpecs)
            {
                await AddAsync(s.Desc, MovementScriptGenerator.Generate(s.Knob, s.Percent));
            }
            // Gravity Direction vector (UE5.3+) baked at the current sliders.
            string gdDesc = string.Format(CultureInfo.InvariantCulture,
                "Movement: Gravity Direction ({0:0.0###}, {1:0.0###}, {2:0.0###})", GravDirX, GravDirY, GravDirZ);
            string gdScript = MovementScriptGenerator.GenerateGravityDirection(GravDirX, GravDirY, GravDirZ);
            await AddAsync(gdDesc, gdScript);
            // Time dilation (Hemmung) — one record per lever baked at the current
            // slider value; stateful (tick = hold value, untick = RESET to natural).
            var timeSpecs = new (string Desc, TimeDilationScriptGenerator.Target Target, double Value)[]
            {
                ($"Time: World ({TeleportScriptGenerator.Num(WorldTimeDilation)}x)",  TimeDilationScriptGenerator.Target.Global, WorldTimeDilation),
                ($"Time: Player ({TeleportScriptGenerator.Num(PawnTimeDilation)}x)", TimeDilationScriptGenerator.Target.Pawn, PawnTimeDilation),
            };
            foreach (var s in timeSpecs)
            {
                await AddAsync(s.Desc, TimeDilationScriptGenerator.Generate(s.Target, s.Value));
            }
            // Fly (Dunste) — one row per key preset (WASD often collides with the game's
            // own movement) + a Noclip toggle. DLL-driven; stateful on/off. Only while
            // Experimental features is on: the Fly card is hidden otherwise, and a CE table
            // should not carry records the UI does not show [FLY-EXPORT-EXPERIMENTAL].
            var flySpecs = new List<(string Desc, string Script)>();
            if (ExperimentalEnabled)
            {
                for (int p = 0; p < FlyScriptGenerator.PresetNames.Length; p++)
                    flySpecs.Add(($"Fly: no-gravity 3D flight ({FlyScriptGenerator.PresetNames[p]})",
                                  FlyScriptGenerator.Generate(FlyScriptGenerator.FlyToggle.Enabled, p)));
                flySpecs.Add(("Fly: Noclip (through walls)",
                              FlyScriptGenerator.Generate(FlyScriptGenerator.FlyToggle.Noclip)));
            }
            foreach (var s in flySpecs)
            {
                await AddAsync(s.Desc, s.Script);
            }
            int total = specs.Length + moveSpecs.Length + 1 + timeSpecs.Length + flySpecs.Count;
            string groups = flySpecs.Count > 0 ? "Teleport + Movement + Time + Fly" : "Teleport + Movement + Time";
            string toggles = flySpecs.Count > 0 ? "movement/time/fly" : "movement/time";
            StatusText = there == total
                ? CeAddOnce.AllText(total)
                : $"Added {ok}/{total} {groups} records to CE " +
                         $"(teleport = momentary; {toggles} = on/off toggle; bind CE hotkeys as you like)." +
                         (there > 0 ? " " + CeAddOnce.SomeText(there) : "");
            _log.Info($"{groups} actions -> CE via AOBMaker ({ok}/{total}, {there} already there)");
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error("Teleport AddActionsToCe failed", ex);
        }
    }

    [RelayCommand]
    private async Task SaveCtAsync()
    {
        try
        {
            var rows = TeleportScriptGenerator.BuildBatchRows(
                ZOffset, TraceChannel, FallbackToCenter,
                RelativeDistance, RelativeHorizontal,
                CoordX, CoordY, CoordZ, CoordSetRotation,
                CoordPitch, CoordYaw, CoordRoll);
            // Movement-tuning toggles (Laufen) baked at the current slider values.
            rows.AddRange(MovementScriptGenerator.BuildBatchRows(
                MoveSpeedMultiplier * 100, GravityMultiplier * 100,
                SuperJumpHeightMultiplier * 100,
                GravDirX, GravDirY, GravDirZ));
            // Time dilation (Hemmung) — World + Player levers baked at each lever's slider.
            rows.AddRange(TimeDilationScriptGenerator.BuildBatchRows(WorldTimeDilation, PawnTimeDilation));
            // Fly (Dunste) — DLL-driven no-gravity flight on/off + noclip on/off.
            if (ExperimentalEnabled)   // [FLY-EXPORT-EXPERIMENTAL], as in Add action records
                rows.AddRange(FlyScriptGenerator.BuildBatchRows());
            string ct = CheatTableBuilder.Build("Teleport — UE5CEDumper", rows);
            var path = await _platform.ShowSaveFileDialogAsync(
                defaultFileName: CheatTableBuilder.DefaultFileName("Teleport", DateTime.Now),
                filterName:      "Cheat Engine Table (*.CT)",
                filterExtension: ".CT");
            if (string.IsNullOrEmpty(path))
            {
                StatusText = "Save .CT cancelled.";
                return;
            }
            await File.WriteAllTextAsync(path, ct,
                new System.Text.UTF8Encoding(encoderShouldEmitUTF8Identifier: false));
            StatusText = $"Saved: {Path.GetFileName(path)}";
            _log.Info($"Teleport .CT saved: {path}");
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error("Teleport SaveCt failed", ex);
        }
    }

    private async Task RefreshMarkersAsync()
    {
        try
        {
            var markers = await _dump.TeleportGetMarkersAsync();
            foreach (var m in markers)
            {
                // slot == -1 is the system "last" sentinel (see Fern get_markers).
                if (m.Slot == -1)
                {
                    LastValid = m.Valid;
                    LastSummary = m.Valid
                        ? MarkerSummary(m.X, m.Y, m.Z, m.Map, m.ParentRelative)
                        : LastEmptySummaryText;
                    continue;
                }
                if (m.Slot < 0 || m.Slot >= Markers.Count) continue;
                var row = Markers[m.Slot];
                row.Valid = m.Valid;
                row.ParentRelative = m.Valid && m.ParentRelative;
                row.Summary = m.Valid
                    ? MarkerSummary(m.X, m.Y, m.Z, m.Map, m.ParentRelative)
                    : "(empty)";
            }
        }
        catch (Exception ex)
        {
            _log.Error("Teleport RefreshMarkers failed", ex);
        }
    }

    private void ApplyPose(TeleportPose p)
    {
        // Raw doubles kept alongside the formatted display strings: the coordinate
        // library's per-row distance needs numbers, and this poll is already running.
        // [TELEPORT-RECALL-PARENTREL] A parent-relative read is not a world position: no distance is measured from it.
        _liveX = p.X; _liveY = p.Y; _liveZ = p.Z; _hasLivePose = !p.ParentRelative;

        PoseX = p.X.ToString("0.000", CultureInfo.InvariantCulture);
        PoseY = p.Y.ToString("0.000", CultureInfo.InvariantCulture);
        PoseZ = p.Z.ToString("0.000", CultureInfo.InvariantCulture);
        PosePitch = p.Pitch.ToString("0.00", CultureInfo.InvariantCulture);
        PoseYaw = p.Yaw.ToString("0.00", CultureInfo.InvariantCulture);
        PoseRoll = p.Roll.ToString("0.00", CultureInfo.InvariantCulture);
        // [W2-TPREL-MAP] A reply with NO map key (teleport_relative; a save whose marker read-back
        // failed) says nothing about the map, and a directional teleport cannot leave it. Writing its
        // "" over PoseMap would re-flag every library row as another map's and let "Add from fields"
        // persist map = "". The source label is the same shape: absent is not "raw".
        bool mapChanged = !p.MapAbsent && !IsSameMap(PoseMap, p.Map);
        if (!p.MapAbsent) PoseMap = p.Map;
        if (!p.SourceAbsent) PoseSource = p.Source;
        // [W2-POSEATTACH-QUIETPOLL] The degraded-read state, for EVERY pose path -- the 0.5s quiet
        // poll included. Kept, like the source label, when the reply carries no read metadata
        // (teleport_relative), and set whenever the reply CARRIES the flag, as the save reply does
        // with no source key.
        if (!p.SourceAbsent || p.ParentRelativeKnown) PoseParentRelative = p.ParentRelative;

        // A map change re-filters the coordinate library (the "current map only"
        // default); otherwise just refresh the distances in place.
        if (mapChanged) ApplyCoordFilter();
        else UpdateCoordDistances();
    }

    // Pose PLUS the movement/pawn readout — only for teleport_get_pose results,
    // which alone carry pawn_addr + velocity/acceleration. The incidental
    // ApplyPose callers (Save marker / directional TP, whose responses lack those
    // fields) must NOT use this, or they would clobber the readout to
    // "unavailable" and clear the pawn address on a perfectly normal pawn.
    private void ApplyPoseAndMovement(TeleportPose p)
    {
        ApplyPose(p);
        PawnAddrDisplay = p.HasPawnAddr ? p.PawnAddr : "";
        ApplyMovement(p);
    }

    // Velocity/acceleration off the CharacterMovement (cm/s, cm/s²). When the
    // pawn has none (HasMovement false), show "—" + an explanatory note rather
    // than a misleading 0 — see TeleportPose.HasMovement.
    private void ApplyMovement(TeleportPose p)
    {
        if (p.HasMovement)
        {
            VelX = p.VelX.ToString("0.0", CultureInfo.InvariantCulture);
            VelY = p.VelY.ToString("0.0", CultureInfo.InvariantCulture);
            VelZ = p.VelZ.ToString("0.0", CultureInfo.InvariantCulture);
            AccX = p.AccX.ToString("0.0", CultureInfo.InvariantCulture);
            AccY = p.AccY.ToString("0.0", CultureInfo.InvariantCulture);
            AccZ = p.AccZ.ToString("0.0", CultureInfo.InvariantCulture);
            Speed = p.Speed.ToString("0.0", CultureInfo.InvariantCulture) + " cm/s";
            MovementNote = "";
        }
        else
        {
            VelX = VelY = VelZ = "—";
            AccX = AccY = AccZ = "—";
            Speed = "—";
            MovementNote = "Velocity/acceleration unavailable — this pawn has no "
                + "CharacterMovement (vehicle / custom movement framework).";
        }
    }

    private void ClearPoseDisplay()
    {
        _hasLivePose = false;
        PoseX = PoseY = PoseZ = "—";
        PosePitch = PoseYaw = PoseRoll = "—";
        PoseMap = PoseSource = "";
        PoseParentRelative = false;   // [W2-POSEATTACH-QUIETPOLL]
        PawnAddrDisplay = "";
        MovementNote = "";
        VelX = VelY = VelZ = "—";
        AccX = AccY = AccZ = "—";
        Speed = "—";
    }

    private void ApplyPov(TeleportPov p)
    {
        PovX = p.CamX.ToString("0.000", CultureInfo.InvariantCulture);
        PovY = p.CamY.ToString("0.000", CultureInfo.InvariantCulture);
        PovZ = p.CamZ.ToString("0.000", CultureInfo.InvariantCulture);
        PovPitch = p.Pitch.ToString("0.00", CultureInfo.InvariantCulture);
        PovYaw = p.Yaw.ToString("0.00", CultureInfo.InvariantCulture);
        PovRoll = p.Roll.ToString("0.00", CultureInfo.InvariantCulture);
        PovFov = p.Fov > 0
            ? p.Fov.ToString("0.0", CultureInfo.InvariantCulture) + "°"
            : "—";
        PovSource = p.Source;
        PovDelta = p.HasPawn
            ? string.Format(CultureInfo.InvariantCulture,
                "Δ to pawn: {0:0.0} uu — Get POV again after a teleport; if this barely " +
                "changes, the camera is independent of the pawn.", p.PawnDistance)
            : "Pawn position unavailable (no possessed pawn?).";
    }

    private void ClearPovDisplay()
    {
        PovX = PovY = PovZ = "—";
        PovPitch = PovYaw = PovRoll = "—";
        PovFov = "—";
        PovSource = "";
        PovDelta = "";
    }

    private void UpdateMarkerRow(int slot, TeleportPose p)
    {
        if (slot < 0 || slot >= Markers.Count) return;
        var row = Markers[slot];
        row.Valid = true;
        row.ParentRelative = p.ParentRelative;
        row.Summary = MarkerSummary(p.X, p.Y, p.Z, p.Map, p.ParentRelative);
    }

    /// <summary>A marker row's summary. [W2-MARKER-PARENTREL] A parent-relative save says so in the row: its
    /// numbers are not world coordinates, so Recall and Force refuse it. [TELEPORT-RECALL-PARENTREL]</summary>
    internal static string MarkerSummary(double x, double y, double z, string map, bool parentRelative)
        => string.Format(CultureInfo.InvariantCulture, "({0:0.0}, {1:0.0}, {2:0.0})  {3}", x, y, z, map)
           + (parentRelative ? "  ⚠ parent-relative (not world)" : "");

    public void Dispose()
    {
        if (_disposed) return;
        _disposed = true;
        if (_autoTimer != null)
        {
            _autoTimer.Stop();
            _autoTimer.Tick -= AutoTick;
            _autoTimer = null;
        }
        if (_experimentalGate != null)
            _experimentalGate.Changed -= OnExperimentalGateChanged;
        if (_aiWriteBlock != null)
            _aiWriteBlock.Changed -= OnAiWriteBlockChanged;
        if (_holdsTimer != null)
        {
            _holdsTimer.Stop();
            _holdsTimer.Tick -= HoldsTick;
            _holdsTimer = null;
        }
        _cursorHotkey?.Dispose();
        _cursorHotkey = null;
        foreach (var live in _markerHotkeys.Values) live.Registration.Dispose();
        _markerHotkeys.Clear();
        // Dispose the filter's KeywordSearchMemory, or its debounce timer outlives the VM.
        _coordFilterMemory.Dispose();
        GC.SuppressFinalize(this);
    }
}

/// <summary>
/// One grid row over a <see cref="CoordEntry"/>. The entry itself stays a plain
/// POCO (it is what the JSON/CSV/Lua codecs serialize); this wrapper adds only the
/// display-side state the grid needs — the live distance and the cross-map flag.
/// </summary>
public partial class CoordRow : ObservableObject
{
    public CoordRow(CoordEntry entry, bool onCurrentMap)
    {
        Entry = entry;
        _onCurrentMap = onCurrentMap;
    }

    public CoordEntry Entry { get; }

    public string Label => Entry.Label;
    public string Group => Entry.Group;
    public string Map => Entry.Map;

    // Display strings use the same canonical text as every wire format, so what the
    // grid shows is exactly what an export writes (D4 in docs/teleport-coord-library-spec.md).
    public string XText => CoordPrecision.Text(Entry.X);
    public string YText => CoordPrecision.Text(Entry.Y);
    public string ZText => CoordPrecision.Text(Entry.Z);
    public string PitchText => CoordPrecision.Text(Entry.Pitch);
    public string YawText => CoordPrecision.Text(Entry.Yaw);
    public string RollText => CoordPrecision.Text(Entry.Roll);

    /// <summary>False when the entry belongs to another map — the grid flags it and
    /// plain Teleport refuses it.</summary>
    [ObservableProperty] private bool _onCurrentMap;

    /// <summary>3D distance from the player, or 0 when no pose is known.</summary>
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(DistanceText))]
    private double _distance;

    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(DistanceText))]
    private bool _hasDistance;

    public string DistanceText => HasDistance ? $"{Distance:N0}" : "—";

    /// <summary>Recompute the distance from a live pose. Only meaningful on the same
    /// map — a cross-map "distance" is a meaningless number, so it is suppressed.</summary>
    public void SetDistanceFrom(double x, double y, double z, bool hasPose)
    {
        if (!hasPose || !OnCurrentMap)
        {
            HasDistance = false;
            Distance = 0;
            return;
        }
        double dx = Entry.X - x, dy = Entry.Y - y, dz = Entry.Z - z;
        Distance = Math.Sqrt(dx * dx + dy * dy + dz * dz);
        HasDistance = true;
    }
}

/// <summary>One marker slot row in the Teleport panel.</summary>
public partial class TeleportMarkerRow : ObservableObject
{
    [ObservableProperty] private int _slot;
    [ObservableProperty] private bool _valid;
    [ObservableProperty] private string _summary = "(empty)";

    /// <summary>[W2-MARKER-PARENTREL] Saved from a parent-relative read: its numbers are not world
    /// coordinates.</summary>
    [ObservableProperty] private bool _parentRelative;

    /// <summary>1-based label for the UI ("Marker 1").</summary>
    public string Label => $"Marker {Slot + 1}";
}

/// <summary>One user-settable hotkey row: a marker Save/Recall slot or a gameplay
/// action, keyed by <see cref="TeleportHotkeyRow.ActionId"/>.</summary>
public partial class TeleportHotkeyRow : ObservableObject
{
    /// <summary>Stable id, persisted with the combo (e.g. "save0", "recall_last",
    /// "fly_toggle"); the rows are built in the constructor.</summary>
    public string ActionId { get; init; } = "";
    public string DisplayName { get; init; } = "";

    /// <summary>One-line description shown as the row's tooltip (what the hotkey does).</summary>
    public string Hint { get; init; } = "";

    /// <summary>Current bound combo label (e.g. "Ctrl+F7"), or "" when unset.</summary>
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(HasBinding))]
    [NotifyPropertyChangedFor(nameof(DisplayLabel))]
    private string _label = "";

    /// <summary>True while this row is waiting for the user to press a combo.</summary>
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(DisplayLabel))]
    [NotifyPropertyChangedFor(nameof(CaptureButtonText))]
    private bool _isCapturing;

    /// <summary>True when a saved combo could not be registered — another app holds
    /// it. Set wherever a saved binding is (re)registered, which is not only startup:
    /// a row held back by the experimental gate registers when the gate turns on.
    /// The label is still shown (so the user knows which combo to free or rebind),
    /// flagged with a warning.</summary>
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(DisplayLabel))]
    private bool _conflicted;

    public bool HasBinding => !string.IsNullOrEmpty(Label);
    public string DisplayLabel => IsCapturing ? "Press keys…"
        : HasBinding ? (Conflicted ? $"{Label} ⚠" : Label)
        : "—";

    /// <summary>"Set" normally, "Cancel" while capturing (the Set button toggles).</summary>
    public string CaptureButtonText => IsCapturing ? "Cancel" : "Set";

}
