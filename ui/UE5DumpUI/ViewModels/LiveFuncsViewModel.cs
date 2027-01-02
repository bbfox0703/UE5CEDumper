using System.Collections.ObjectModel;
using System.ComponentModel;
using System.Globalization;
using System.Linq;
using System.Text;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using UE5DumpUI.Core;
using UE5DumpUI.Helpers;
using UE5DumpUI.Models;

namespace UE5DumpUI.ViewModels;

/// <summary>
/// ViewModel for the Live Funcs panel — the Live ProcessEvent Call Profiler.
///
/// Behaviour-based UFunction discovery (the root-cause answer to "which function
/// does this game call to open the shop / dash?", which name heuristics can't):
/// 1. Start → DLL forces the game-thread ProcessEvent hook up and begins counting
///    every UFunction the game dispatches.
/// 2. The user ALT-TABs to the game and performs the action (open shop, dash).
/// 3. Stop → freezes the table; the VM immediately fetches + ranks it by fire count.
///
/// The ranked rows hand off to Live Walker (open the function on a live instance)
/// exactly like the Interesting Functions finder, so the discovered function can be
/// invoked right away.
/// </summary>
public partial class LiveFuncsViewModel : ViewModelBase
{
    private readonly IDumpService _dump;
    private readonly ILoggingService _log;
    /// <summary>The save dialog Save .jsonl asks for a path; null in hosts without one, where Save does nothing.</summary>
    private readonly IPlatformService? _platform;

    /// <summary>[EXTPR-539-540-2026-10-02] How many rows a fetch asks the DLL for, as a power of two (the
    /// slider's position). The DLL ranks the recording by call count and sends the top rows, so a small limit
    /// cuts exactly the low-count functions this panel is for; the user raises it when the status says rows
    /// were cut. The panel's slider has the same bounds; a value from ui-options.json is clamped here.</summary>
    internal const int FetchLimitMinExponent = 6;
    internal const int FetchLimitMaxExponent = 15;
    [ObservableProperty] private int _fetchLimitExponent = 9;

    /// <summary>The fetch limit itself, 2^<see cref="FetchLimitExponent"/>.</summary>
    public int FetchLimit => 1 << FetchLimitExponent;

    /// <summary>[EXTPR-539-540-2026-10-02] Hide rows with fewer calls than 2^<see cref="MinCallsExponent"/>.
    /// Read at Start and kept for that capture, so the rows on screen never change under a moved slider (the
    /// maintainer's choice over filtering at once). Only the view is filtered: SetBaseline reads every fetched row,
    /// or an idle function with few calls would be missing from the baseline and come back as a false NEW.</summary>
    internal const int MinCallsMinExponent = 0;
    internal const int MinCallsMaxExponent = 5;
    [ObservableProperty] private int _minCallsExponent;

    /// <summary>The minimum itself, 2^<see cref="MinCallsExponent"/>.</summary>
    public int MinCalls => 1 << MinCallsExponent;

    /// <summary>The minimum the running or last capture was started with, and the one the rows on screen were
    /// fetched under. They differ between a Start and its first fetch, and stay apart when a recording ends without
    /// one (leaving the tab, a disconnect, a failed Stop): the rows on screen keep their own minimum.</summary>
    private int _captureMinCalls = 1;
    private int _shownMinCalls = 1;

    /// <summary>The lowest call count on the last page. Every row a higher fetch limit would add has at most this
    /// many calls, so when it is below Min calls the added rows would all be hidden.</summary>
    private long _lastPageMinCount;

    /// <summary>The limit a running recording fetches with, fixed at Start: a peek and Stop's own fetch then
    /// rank the same table the same way whatever happens to the slider meanwhile (it is disabled while
    /// recording, but a value can still reach the property).</summary>
    private int _recordingFetchLimit;

    /// <summary>Full unfiltered result set — the filter rebuilds <see cref="Results"/> from this.</summary>
    private List<PeProfileEntry> _allEntries = new();

    /// <summary>Baseline fire counts keyed by "ClassName::FuncName" (stable across GC,
    /// unlike a transient instance address). Empty = no baseline captured. When Diff
    /// mode is on, each fetch is compared against this to surface action-specific
    /// functions (new / increased) instead of per-frame Tick noise.</summary>
    private Dictionary<string, long> _baseline = new();

    /// <summary>Rows the DLL actually sent for the last fetch, and the distinct count it
    /// recorded BEFORE the cap. The DLL sorts the whole table by count desc and emits only
    /// the first <see cref="FetchLimit"/> rows, while <c>distinct_funcs</c> stays pre-cap
    /// (pipe-protocol.md), so <c>shown &lt; distinct</c> — less the per-frame functions left out on request and the
    /// ones the DLL had no name for — is a conservative, correct test for "not everything is on screen" — it is also
    /// true when an older DLL drops the functions unloaded since they fired or a
    /// cooperative abort cuts the emit loop short, and all of these mean the same thing to the user.</summary>
    private int _lastShown;
    private int _lastDistinct;
    private long _lastTotalCalls;
    /// <summary>[TRACE-UNLOADED-NAMES] The last fetch's whole-table counts: functions unloaded since they fired (sent,
    /// named from their first call) and functions with no name at all (never sent, so not "cut" by the limit). 0 from
    /// a DLL older than the counts.</summary>
    private int _lastUnloaded;
    private int _lastUnnamed;
    internal int LastUnloadedFuncs => _lastUnloaded;
    internal int LastUnnamedFuncs => _lastUnnamed;
    /// <summary>Whether the DLL was still recording when the rows on screen were fetched (a peek).</summary>
    private bool _lastRecordingAtFetch;

    /// <summary>Was the page the baseline was captured from truncated, and how big was the
    /// table it came from? This matters more than it looks: the DLL's cap keeps the HIGHEST
    /// counts, and this panel exists to find a function with a LOW one. A baseline taken
    /// from a capped page is missing exactly the rare idle functions, so on the action fetch
    /// they miss <c>_baseline</c>, get flagged IsNew, sort to the very top and survive the
    /// default New/changed-only filter — the tool then presents fabricated rows as the
    /// answer. We still allow it (refusing would disable Diff on precisely the busy games it
    /// is for), but NEW then means "not in the idle top N", not "did not fire while idle",
    /// and both status lines have to say so.</summary>
    private bool _baselineTruncated;
    private int  _baselineDistinct;

    /// <summary>The limit the last fetch asked for, and whether the baseline's page was cut by ITS limit and at
    /// which value. An incomplete page is not always the cap's doing: the DLL leaves out functions it has no name
    /// for (an older DLL also leaves out every one unloaded since it fired; all are still counted in
    /// distinct_funcs), and an abort can cut the emit loop. Only a page that came back as long as the limit was cut
    /// by it, and only then does a higher limit bring rows back.</summary>
    private int  _lastLimit;
    private bool _baselineCapHit;
    private int  _baselineLimit;

    /// <summary>True when the last fetch did not show every recorded function it was asked for: the per-frame ones
    /// the DLL left out on request are not missing, and neither are the ones it had no name to send for.</summary>
    private bool LastTruncated => _lastShown < _lastDistinct - _lastPerFrameHidden - _lastUnnamed;

    /// <summary>The last page was cut by the fetch limit itself (see <see cref="_lastLimit"/>).</summary>
    private bool LastCapHit => LastTruncated && _lastShown >= _lastLimit;

    private static bool BelowMaximum(int limit) => limit < (1 << FetchLimitMaxExponent);

    /// <summary>[EXTPR-539-540-2026-10-02] Would a higher Fetch limit show what is missing? For the last page,
    /// or for the baseline in diff mode (which then has to be recorded again). Picks the remedy the status
    /// lines offer.</summary>
    internal bool RaiseFetchLimitHelps =>
        LastPageRaiseHelps
        || (_baseline.Count > 0 && _baselineCapHit && BelowMaximum(_baselineLimit));

    /// <summary>The last page's part of <see cref="RaiseFetchLimitHelps"/>. The baseline's part ignores Min calls,
    /// because SetBaseline reads every fetched row.</summary>
    private bool LastPageRaiseHelps =>
        LastCapHit && BelowMaximum(_lastLimit) && _lastPageMinCount >= _shownMinCalls;

    [ObservableProperty] private bool   _isRecording;
    [ObservableProperty] private string _filterText = "";
    [ObservableProperty] private string _statusText = "Click Start, do an in-game action (open shop / dash), then Stop.";
    [ObservableProperty] private bool   _isBusy;
    [ObservableProperty] private ObservableCollection<PeProfileEntry> _results = new();
    /// <summary>Keeps the Results grid's selection and scroll position across filter edits
    /// [KEYWORD-BOX-VIEW-KEEP]; the panel attaches the grid to it. Keyed on the UFunction
    /// address because every fetch makes new row objects for the same functions.</summary>
    public FilterViewKeeper ResultsView { get; } = new()
    {
        KeyOf = o => o is PeProfileEntry e && !string.IsNullOrEmpty(e.FuncAddr) ? e.FuncAddr : o,
    };
    [ObservableProperty] private PeProfileEntry? _selectedResult;
    /// <summary>When on (and a baseline exists), show Δ vs baseline and rank
    /// new/increased functions to the top instead of ranking by raw call count.</summary>
    [ObservableProperty] private bool   _diffMode;
    /// <summary>In diff mode: show ONLY functions that are new or fired more than the
    /// baseline — the action-specific set. Off shows the full diff.</summary>
    [ObservableProperty] private bool   _newChangedOnly = true;
    /// <summary>Hide functions whose owning class is a UI widget (UUserWidget-derived).
    /// A widget's own methods all fire on creation, flooding a shop/menu diff — the
    /// opener you want lives on a persistent controller/subsystem, not the widget.</summary>
    [ObservableProperty] private bool   _hideWidgets;
    /// <summary>Hide event handlers / delegate signatures (On*/callbacks — FUNC_Event /
    /// FUNC_Delegate). Those are reactions the engine fires AT the game, not imperative
    /// functions you'd invoke; hiding them leaves the callable entry points.</summary>
    [ObservableProperty] private bool   _hideEvents;
    /// <summary>Show ONLY functions firing at a regular timer-like cadence:
    /// enough fires, a low coefficient-of-variation, and a period outside the per-frame
    /// (Tick) band. The behaviour-based way to find the callback that drives a cooldown /
    /// spawn / DoT — record while IDLE (the inverse of the action-diff flow). Native
    /// C++/lambda timers bypass ProcessEvent and never appear, so this is an aid.</summary>
    [ObservableProperty] private bool   _periodicOnly;
    /// <summary>Sort by call-stream order (earliest first fire at the top) instead of by
    /// count/diff. The causal ordering: an action's entry point fires before the reactions
    /// it triggers, so combined with New/changed-only this floats the true opener to the top.</summary>
    [ObservableProperty] private bool   _earliestFirst;

    /// <summary>[LIVEFUNCS-HIDE-PERFRAME] Ask the DLL to leave out the functions that fire every frame through the
    /// recording, BEFORE the fetch limit, so its rows go to the low-count functions this panel is for (a filter here
    /// could not bring back what the limit cut). Opt-in; fixed at Start like the fetch limit.</summary>
    [ObservableProperty] private bool   _hidePerFrame;

    /// <summary>The option a running recording fetches with, fixed at Start (see <see cref="_recordingFetchLimit"/>).</summary>
    private bool _recordingHidePerFrame;

    /// <summary>Whether the rows on screen were asked for without the per-frame functions, whether the DLL did it
    /// (one older than the option answers no count and leaves nothing out), and how many it left out. Those are no
    /// rows the limit cut, so the cut is counted without them.</summary>
    private bool _lastPerFrameAsked;
    private bool _lastPerFrameEffective;
    private int  _lastPerFrameHidden;
    /// <summary>Whether the baseline's page had the per-frame functions left out: against a page fetched the other
    /// way, every one of them reads NEW, or is missing.</summary>
    private bool _baselinePerFrameEffective;

    /// <summary>Which functions the last page and the baseline's page left out as per-frame, by address. The DLL
    /// decides per recording, so a Tick left out of an idle baseline comes back in an action that paused the game for
    /// a menu; with no baseline row it would read NEW, at the top of the list the baseline exists to clean.</summary>
    private HashSet<string> _lastPerFrameAddrs = new(StringComparer.OrdinalIgnoreCase);
    private HashSet<string> _baselinePerFrameAddrs = new(StringComparer.OrdinalIgnoreCase);

    internal int LastPerFrameHidden => _lastPerFrameHidden;
    internal bool PerFrameUnsupported => _lastPerFrameAsked && !_lastPerFrameEffective;
    internal bool BaselinePerFrameMismatch => _baseline.Count > 0 && _baselinePerFrameEffective != _lastPerFrameEffective;

    /// <summary>What the status line adds about the option: the count left out, or that this DLL cannot.</summary>
    private string PerFrameNote() =>
        PerFrameUnsupported ? StringLookup("str.LF.PerFrame.Unsupported")
        : _lastPerFrameEffective ? Say("str.LF.PerFrame.Hidden", _lastPerFrameHidden)
        : "";

    /// <summary>[TRACE-UNLOADED-NAMES] What the status line adds about functions no longer at their address.</summary>
    private string UnloadedNote() =>
        (_lastUnloaded > 0 ? Say("str.LF.Unloaded.Note", _lastUnloaded) : "")
        + (_lastUnnamed > 0 ? Say("str.LF.Unnamed.Note", _lastUnnamed) : "");
    [ObservableProperty] private string _baselineStatus = "No baseline — record idle, then Set Baseline.";
    /// <summary>[LF-COMPACT-TOP] The baseline's line speaks only with a baseline, or with Diff on and none: the one time a
    /// missing baseline is news. Shown always, it spent a line of the panel on a hint, which Set Baseline's tooltip
    /// carries now.</summary>
    public bool BaselineStatusVisible => _baseline.Count > 0 || DiffMode;

    /// <summary>Per-session remembered filter keywords (LRU) surfaced as the filter
    /// box's AutoCompleteBox suggestions — see <see cref="KeywordSearchMemory"/>.
    /// The match count is client-side and synchronous, so Schedule (not Commit) is
    /// the correct hook.</summary>
    private readonly KeywordSearchMemory _filterMemory;
    public ObservableCollection<string> FilterHistory => _filterMemory.History;

    /// <summary>Raised by the per-row "Live" action so MainWindow can open the
    /// function in Live Walker (a live object of the class or a subclass, else Class Struct).
    /// Payload = (className, funcName). Mirrors InterestingFunctionsViewModel.</summary>
    public event Action<string, string>? NavigateToFunction;

    /// <summary>
    /// Raised by the per-row "Name" action: ask the host to put <c>text</c> on the clipboard. Returns whether it ACTUALLY
    /// arrived, so the raiser can decide what to claim.
    ///
    /// <para><b>Why this is <c>Func&lt;string, Task&lt;bool&gt;&gt;</c> and not
    /// <c>Action&lt;string&gt;</c>.</b> As an <c>Action</c> the handler would be an async
    /// lambda, i.e. effectively <c>async void</c>: <c>Invoke</c> would return at the first
    /// <c>await</c>, so the caller's <c>StatusText = "Copied ..."</c> would run BEFORE the
    /// copy was even attempted, and the bool the handler eventually got would have nowhere
    /// to go.</para>
    ///
    /// <para>⚠ A multicast <c>Func</c> returns only the LAST handler's value. Each of
    /// these events is wired exactly once, in <c>MainWindowViewModel</c>; a second
    /// subscriber would silently decide the answer for everyone.</para>
    /// </summary>
    public event Func<string, Task<bool>>? RequestCopyText;

    /// <summary>Where the panel's sentences come from: en.axaml, through Res. A unit test has no Avalonia application
    /// for Res to ask, so it reads en.axaml itself and hands it in here, and checks the sentences a user reads.</summary>
    internal Func<string, string> StringLookup { get; set; } = Res.Get;

    private string Say(string key, params object[] args)
    {
        string template = StringLookup(key);
        return template.Length == 0 ? "" : Res.FormatTemplate(template, args);
    }

    /// <summary>[AOBMAKER-EVAL-2026-09-29] The shared AOBMaker availability the ASM button reads. Never null:
    /// without a bridge it simply stays unavailable.</summary>
    public Helpers.AobMakerStatus AobMaker { get; }

    // ---- [LIVEFUNCS-TIMELINE-2026-10-04] The call trace: armed by this panel's Start, read in the Call Trace tab.
    // Experimental: the controls show, a Start asks for a trace, and a kept trace is offered ([LF-EXPOFF-TRACE]),
    // only while the experimental tabs are on.
    // The plan and its decisions: docs/live-funcs-timeline-plan.md.

    private readonly IExperimentalGate? _experimentalGate;
    public bool TraceAvailable => _experimentalGate?.IsEnabled ?? false;

    /// <summary>The trace buffer as a power of two in MB: 32 to 512. How much the game can spare is the user's
    /// call; the estimate beside the slider says how long it would last.</summary>
    internal const int TraceBufferMinExponent = 5;
    internal const int TraceBufferMaxExponent = 9;
    [ObservableProperty] private bool _traceEnabled;
    [ObservableProperty] private int _traceBufferExponent = 6;
    /// <summary>Leave out the functions the previous recording found firing every frame.</summary>
    [ObservableProperty] private bool _traceExcludePerFrame;
    public int TraceBufferMb => 1 << TraceBufferExponent;
    public string TraceBufferText => Say("str.LF.Trace.BufferMb", TraceBufferMb);

    /// <summary>Two 40-byte records per call: its entry and its return.</summary>
    internal const int TraceBytesPerCall = 80;
    /// <summary>The last fetch's calls per second over the window its table covers; 0 before any.</summary>
    private double _lastCallsPerSecond;
    internal double LastCallsPerSecond => _lastCallsPerSecond;

    /// <summary>Seconds a buffer of <paramref name="bytes"/> keeps when every call is traced at
    /// <paramref name="callsPerSecond"/>; ticked functions and the per-frame exclusion make it last longer.</summary>
    internal static double EstimateSeconds(long bytes, double callsPerSecond)
        => callsPerSecond <= 0 ? 0 : bytes / (callsPerSecond * TraceBytesPerCall);

    public string TraceEstimate
    {
        get
        {
            if (_lastCallsPerSecond <= 0) return StringLookup("str.LF.Trace.EstimateNone");
            double s = EstimateSeconds((long)TraceBufferMb << 20, _lastCallsPerSecond);
            string span = s < 120 ? Say("str.LF.Trace.Seconds", Math.Round(s))
                                  : Say("str.LF.Trace.Minutes", Math.Round(s / 60, 1));
            return Say("str.LF.Trace.Estimate", span, Math.Round(_lastCallsPerSecond));
        }
    }

    // [TRACE-UI-LOAD-MEMORY] What a buffer that fills costs, from the buffer alone, so it shows before any
    // recording. The game commits the whole ring at Start and holds it until this UI has read it. While this UI loads
    // it holds the window (the ring's own size), the trace's columns (73 of every 80 bytes a call takes in the ring)
    // and the tree's state, plus one page's reply in flight; after the load, only the columns and the tree. 2 x N is
    // that structure; the extra quarter is the margin "up to" needs to hold over the load's start. What the UI
    // already held before the load is not the trace's cost.
    internal const double TraceUiPeakFactor = 2.25;
    internal const int    TraceUiPageMb     = 45;
    // [LIVEFUNCS-UI-SNAP-MEMORY] The parameter copies a load keeps (SnapCopyKeeper): their raw bytes, the snapshot
    // buffer at most, and their decoded values, which for a large struct weigh some 27 times the raw bytes, up to the
    // decoded budget. Sharing what recurs usually keeps them far below this; the line states the bound.
    internal const int SnapDecodedPerRaw = 27;
    public int TraceUiSnapMb => AnySnapshotChoice
        ? SnapshotBufferMb + Math.Min(Constants.SnapDecodedBudgetMb, SnapDecodedPerRaw * SnapshotBufferMb)
        : 0;
    public int TraceGameMb   => TraceBufferMb + (AnySnapshotChoice ? SnapshotBufferMb : 0);
    public int TraceUiPeakMb => (int)(TraceBufferMb * TraceUiPeakFactor) + TraceUiPageMb + TraceUiSnapMb;
    public int TraceUiHeldMb => TraceBufferMb + TraceUiSnapMb;
    /// <summary>Physical memory free when last asked (MB); long.MaxValue when unknown.</summary>
    private long _availableMb = long.MaxValue;
    /// <summary>Above the memory free now, the estimate is a warning; Start still runs.</summary>
    public bool TraceMemoryOverAvailable => _availableMb != long.MaxValue && TraceGameMb + TraceUiPeakMb > _availableMb;
    public string TraceMemoryEstimate => Say(
        TraceMemoryOverAvailable ? "str.LF.Trace.MemoryOver" : "str.LF.Trace.Memory",
        MemText(TraceGameMb), MemText(TraceUiPeakMb), MemText(TraceUiHeldMb), MemText(_availableMb));

    private string MemText(long mb) => mb < 1024 ? Say("str.LF.Trace.BufferMb", mb)
                                                 : Say("str.LF.Trace.Gb", mb / 1024.0);

    /// <summary>Read the free memory again: when the slider moves, when Trace is ticked, when the tab is shown, when
    /// the experimental tabs change, and at Start -- memory moves while the slider waits (a game launched after the
    /// UI takes most of it).</summary>
    private void RefreshAvailableMemory()
    {
        long bytes = _platform?.GetAvailablePhysicalMemoryBytes() ?? long.MaxValue;
        _availableMb = bytes == long.MaxValue ? long.MaxValue : bytes >> 20;
        OnPropertyChanged(nameof(TraceMemoryOverAvailable));
        OnPropertyChanged(nameof(TraceMemoryEstimate));
    }

    partial void OnTraceEnabledChanged(bool value)
    {
        RefreshAvailableMemory();
        OnPropertyChanged(nameof(CanSnapshot));
    }

    // ---- [LIVEFUNCS-STEP2] Parameter snapshots: chosen by name, taken by the trace. The design is
    // docs/live-funcs-timeline-plan.md, "Step 2 design".

    /// <summary>The functions whose parameters the next traced Start copies, by name (FunctionTickSet's rules).</summary>
    private readonly FunctionTickSet _snapChosen = new();
    /// <summary>The chosen functions as Class::Func, for this panel and the Call Trace tab's read-only copy.</summary>
    public ObservableCollection<string> SnapshotFunctions { get; } = new();
    public bool HasSnapshotChoices => SnapshotFunctions.Count > 0;
    public string SnapshotCountText => Say("str.LF.Snap.Count", SnapshotFunctions.Count);
    /// <summary>Parameters can be chosen: the rows can be ticked, and the trace is on (snapshots ride on it).</summary>
    public bool CanSnapshot => CanTick && TraceEnabled;

    /// <summary>The snapshot buffer as a power of two in MB: 8 to 128, default 32.</summary>
    internal const int SnapshotBufferMinExponent = 3;
    internal const int SnapshotBufferMaxExponent = 7;
    [ObservableProperty] private int _snapshotBufferExponent = 5;
    public int SnapshotBufferMb => 1 << SnapshotBufferExponent;
    public string SnapshotBufferText => Say("str.LF.Trace.BufferMb", SnapshotBufferMb);

    /// <summary>The budget a Start sends (the DLL's defaults).</summary>
    internal const int SnapshotPerFuncPerSec = 1000;
    internal const int SnapshotTotalPerSec = 10000;

    // ---- [LIVEFUNCS-STEP3] Native stacks: chosen by name like the parameters, in a column of their own, held in
    // the same snapshot buffer. The design is docs/live-funcs-step3-design.md.

    /// <summary>The functions whose native stack the next traced Start takes, by name (FunctionTickSet's rules).</summary>
    private readonly FunctionTickSet _stackChosen = new();
    /// <summary>The functions chosen for a stack, as Class::Func.</summary>
    public ObservableCollection<string> StackFunctions { get; } = new();
    public bool HasStackChoices => StackFunctions.Count > 0;
    public string StackCountText => Say("str.LF.Stack.Count", StackFunctions.Count);

    /// <summary>What a Start sends for every stack, the budget under Standard: the DLL's defaults. The depth has no
    /// control; a test reads Linie.h and pins these to it.</summary>
    internal const int StackDepth = 16;
    internal const int StackPerFuncPerSec = 25;
    internal const int StackTotalPerSec = 50;
    /// <summary>The Low budget: half of Standard, rounded down, for a slower machine or a game where a capture costs
    /// more. A test reads Linie.h and pins these to it.</summary>
    internal const int StackLowPerFuncPerSec = 12;
    internal const int StackLowTotalPerSec = 25;

    private bool _stackBudgetLow;
    /// <summary>The Low budget for the next Start's stacks; false is Standard. Not saved in ui-options.json with the
    /// panel's other options: every app run starts at Standard. Refused while recording, as the radios are disabled
    /// then: the recording runs on the budget it started with, and the radios go on showing it.</summary>
    public bool StackBudgetLow
    {
        get => _stackBudgetLow;
        set
        {
            if (value == _stackBudgetLow) return;
            if (!IsRecording) _stackBudgetLow = value;
            // Raised for a refused write too, so a control that sent it reads the kept value back.
            OnPropertyChanged();
            OnPropertyChanged(nameof(StackBudgetStandard));
            RaiseStackEstimate();
        }
    }

    /// <summary>The Standard radio's side of <see cref="StackBudgetLow"/>. Only a check writes: when the Low radio is
    /// checked, the group's uncheck of this one arrives as false, and the Low radio has written its own true.</summary>
    public bool StackBudgetStandard
    {
        get => !StackBudgetLow;
        set { if (value) StackBudgetLow = false; }
    }

    /// <summary>What a Start sends for every stack ring, and for all of them together, under the budget chosen.</summary>
    private int StackBudgetPerFunc => StackBudgetLow ? StackLowPerFuncPerSec : StackPerFuncPerSec;
    private int StackBudgetTotal => StackBudgetLow ? StackLowTotalPerSec : StackTotalPerSec;

    public string StackStandardTip => Say("str.Tip.LF.Stack.Standard", StackPerFuncPerSec, StackTotalPerSec);
    public string StackLowTip => Say("str.Tip.LF.Stack.Low", StackLowPerFuncPerSec, StackLowTotalPerSec);

    /// <summary>A Start allocates the snapshot buffer for any choice that fills it.</summary>
    private bool AnySnapshotChoice => _snapChosen.Count > 0 || _stackChosen.Count > 0;

    /// <summary>Asked before a per-frame function is chosen for a native stack, with the question to show. The view
    /// sets it; without one, a per-frame function is not chosen.</summary>
    public Func<string, Task<bool>>? ConfirmStackPerFrame { get; set; }
    /// <summary>Answered yes on this connection, so a later per-frame choice is made at once. A no does not count
    /// as asked. A disconnect clears it: a capture's cost is the game's, and the next connection may be another game.</summary>
    private bool _stackPerFrameConfirmed;

    /// <summary>Choose or drop a row's native stack. Refused whenever a parameter choice is (<see cref="CanSnapshot"/>),
    /// and on a keyless row, as a stack is chosen by name; a function with no parameters still has a stack. Choosing a
    /// per-frame function asks first: chosen alone, it takes a stack every frame, up to the budget. Per-frame is
    /// decided by name, as the choice takes every row of the name: a function reloaded at a new address can run every
    /// frame there while the row clicked, at its old one, is plain.</summary>
    [RelayCommand]
    private async Task ToggleStack(PeProfileEntry? row)
    {
        if (row == null || !CanSnapshot || !row.CanChooseStack) return;
        string key = Key(row);
        bool perFrame = row.IsPerFrame || _allEntries.Any(e => e.IsPerFrame && Key(e) == key);
        if (perFrame && !_stackChosen.Contains(row) && !_stackPerFrameConfirmed)
        {
            var confirm = ConfirmStackPerFrame;
            bool yes = confirm != null
                       && await confirm(Say("str.LF.Stack.PerFrame.Message", key, StackBudgetPerFunc, StackBudgetTotal));
            // The question can outlive its connection: a yes given after a disconnect is for rows of the old process.
            if (!yes || !CanSnapshot)
            {
                // The box flipped on the click, and the value it should read again has not changed.
                row.RaiseIsStackChosen();
                return;
            }
            _stackPerFrameConfirmed = true;
        }
        bool chosen = _stackChosen.Toggle(row, _allEntries);
        foreach (var e in _allEntries.Where(e => Key(e) == key)) e.IsStackChosen = chosen && e.CanChooseStack;
        row.IsStackChosen = chosen;
        RefreshSnapshotList();
    }

    partial void OnSnapshotBufferExponentChanged(int value)
    {
        int clamped = Math.Clamp(value, SnapshotBufferMinExponent, SnapshotBufferMaxExponent);
        if (clamped != value)
        {
            SnapshotBufferExponent = clamped;   // re-enters with the clamped value
            return;
        }
        OnPropertyChanged(nameof(SnapshotBufferMb));
        OnPropertyChanged(nameof(SnapshotBufferText));
        RaiseSnapshotEstimate();
    }

    [RelayCommand]
    private void ToggleSnapshot(PeProfileEntry? row)
    {
        if (row == null || !CanSnapshot || !row.CanChooseSnapshot) return;
        bool chosen = _snapChosen.Toggle(row, _allEntries);
        string key = Key(row);
        foreach (var e in _allEntries.Where(e => Key(e) == key)) e.IsSnapChosen = chosen && e.CanChooseSnapshot;
        row.IsSnapChosen = chosen;
        RefreshSnapshotList();
    }

    [RelayCommand]
    private void ClearSnapshots()
    {
        if (IsRecording) return;
        // A stack choice fills the snapshot buffer too, so its Clear drops the stacks as well.
        _snapChosen.Clear();
        _stackChosen.Clear();
        foreach (var e in _allEntries) { e.IsSnapChosen = false; e.IsStackChosen = false; }
        RefreshSnapshotList();
    }

    /// <summary>Choose every shown row that can be chosen -- what the filter and check boxes leave,
    /// per-frame rows included; the status says what was left out.</summary>
    [RelayCommand]
    private void SnapshotShownRows()
    {
        if (!CanSnapshot) return;
        int added = 0, skipped = 0;
        foreach (var row in Results.ToList())
        {
            if (!row.CanChooseSnapshot) { skipped++; continue; }
            if (_snapChosen.Contains(row)) continue;
            _snapChosen.Add(row, _allEntries);
            added++;
        }
        foreach (var e in _allEntries) e.IsSnapChosen = _snapChosen.Contains(e) && e.CanChooseSnapshot;
        RefreshSnapshotList();
        LastSnapshotBulkSkipped = skipped;
        StatusText = Say("str.LF.Snap.BulkDone", added, skipped);
    }

    /// <summary>The shown rows the last bulk choice left out (no key, or no parameters).</summary>
    internal int LastSnapshotBulkSkipped { get; private set; }

    private void RefreshSnapshotList()
    {
        SnapshotFunctions.Clear();
        foreach (var k in _snapChosen.Names) SnapshotFunctions.Add(k);
        StackFunctions.Clear();
        foreach (var k in _stackChosen.Names) StackFunctions.Add(k);
        OnPropertyChanged(nameof(HasSnapshotChoices));
        OnPropertyChanged(nameof(SnapshotCountText));
        OnPropertyChanged(nameof(HasStackChoices));
        OnPropertyChanged(nameof(StackCountText));
        OnPropertyChanged(nameof(TraceGameMb));
        OnPropertyChanged(nameof(TraceMemoryOverAvailable));
        OnPropertyChanged(nameof(TraceMemoryEstimate));
        RaiseSnapshotEstimate();
        RaiseStackEstimate();
    }

    // ---- The snapshot estimate, from the last fetch's rates. Pure, like EstimateSeconds, so a test pins it.

    /// <summary>The window the last fetch's counts cover (ms); 0 before any.</summary>
    private long _lastWindowMs;

    /// <summary>One chosen function as the estimate sees it.</summary>
    internal readonly record struct SnapRate(string Name, double CallsPerSec, int ParmsSize, uint FunctionFlags);

    internal readonly record struct SnapEstimate(double CallsPerSec, double AdmittedPerSec, double SkippedPerSec,
                                                 double MbPerMinute, long SlotsPerRing, long CallsKept,
                                                 string Busiest, double BusiestSeconds)
    {
        /// <summary>The DLL refuses a Start whose rings keep fewer than this many slots.</summary>
        public bool TooSmall => SlotsPerRing < SnapMinSlots;
    }

    // The DLL's numbers (Linie.h); a test reads that header and pins these to it.
    internal const int SnapMaxCopy = 2048;
    internal const int SnapUnknownCopy = 256;
    internal const int SnapMinSlots = 8;
    internal const int SnapHeaderBytes = 24;
    internal const uint FuncHasOutParms = 0x00400000;

    /// <summary>A ring's slot payload for a parameter block of <paramref name="parmsSize"/> (Linie::RingCapFor).</summary>
    internal static int RingCapFor(int parmsSize)
        => parmsSize <= 0 ? SnapUnknownCopy : (Math.Min(parmsSize, SnapMaxCopy) + 7) & ~7;

    /// <summary>Slots one call takes: its entry copy, and a copy after it when the function may have outputs. Flags
    /// cannot tell a lone return value (no FUNC_HasOutParms, measured), so they count it as one: the MB figure below
    /// takes two for every call, an upper bound.</summary>
    internal static int SlotsPerCall(uint functionFlags)
        => functionFlags == 0 || (functionFlags & FuncHasOutParms) != 0 ? 2 : 1;

    /// <summary>[LIVEFUNCS-STEP3] A stack ring's slot: its header and 8 bytes a frame (Linie's StackRingCap).</summary>
    internal const int StackSlotBytes = SnapHeaderBytes + 8 * StackDepth;

    /// <summary>The chosen functions' rates against the budgets, and the slots every ring keeps (K). Stack rings take
    /// no rates, but they share the buffer and its K: the DLL divides the same bytes among parameter and stack
    /// rings alike, so leaving them out would promise slots the DLL does not give and miss its refusal.</summary>
    internal static SnapEstimate EstimateSnapshots(IReadOnlyList<SnapRate> chosen, long snapBytes, int perFunc, int total,
                                                   int stackRings = 0)
    {
        stackRings = Math.Max(0, stackRings);
        if (chosen.Count == 0 && stackRings == 0) return default;
        double rate = 0, admitted = 0, bytesPerSec = 0;
        long perRound = (long)stackRings * StackSlotBytes;
        var admit = new double[chosen.Count];
        for (int k = 0; k < chosen.Count; k++)
        {
            admit[k] = Math.Min(chosen[k].CallsPerSec, perFunc);
            rate += chosen[k].CallsPerSec;
            admitted += admit[k];
            perRound += SnapHeaderBytes + RingCapFor(chosen[k].ParmsSize);
        }
        double scale = admitted > total && admitted > 0 ? total / admitted : 1.0;
        string busiest = "";
        double busiestRate = 0;
        for (int k = 0; k < chosen.Count; k++)
        {
            admit[k] *= scale;
            bytesPerSec += admit[k] * 2 * (SnapHeaderBytes + RingCapFor(chosen[k].ParmsSize));
            if (admit[k] > busiestRate) { busiestRate = admit[k]; busiest = chosen[k].Name; }
        }
        admitted *= scale;
        long rings = chosen.Count + stackRings;   // every ring is 64-aligned: the DLL sets 64 bytes a ring aside
        long slots = snapBytes > 64L * rings ? (snapBytes - 64L * rings) / perRound : 0;
        long kept = slots / 2;   // at least: a call with a copy after it takes two slots
        return new SnapEstimate(rate, admitted, Math.Max(0, rate - admitted), bytesPerSec * 60 / (1 << 20), slots, kept,
                                busiest, busiestRate > 0 ? kept / busiestRate : double.PositiveInfinity);
    }

    /// <summary>A chosen name's calls a second over the last fetch's window: every row of the name, as a function that
    /// reloaded at a new address is one choice and one ring. 0 when the fetch did not show it, or had no window.</summary>
    private double LastRateOf(string name)
    {
        double seconds = _lastWindowMs / 1000.0;
        return seconds > 0 ? _allEntries.Where(e => Key(e) == name).Sum(e => e.Count) / seconds : 0;
    }

    private List<SnapRate> ChosenRates()
    {
        var list = new List<SnapRate>();
        foreach (var name in _snapChosen.Names)
        {
            uint flags = _allEntries.Where(e => Key(e) == name).Select(e => e.FunctionFlags).FirstOrDefault(f => f != 0);
            list.Add(new SnapRate(name, LastRateOf(name), _snapChosen.ParmsSizeOf(name), flags));
        }
        return list;
    }

    /// <summary>The trace's own estimate for the snapshot warning's comparison: of every call when nothing is ticked or
    /// chosen, else of the ticked and chosen rows, for parameters or a stack (a lone record is 80 bytes a call too) --
    /// what a scoped trace mostly holds.</summary>
    private double TraceSecondsForComparison()
    {
        double rate = _lastCallsPerSecond;
        if (_ticked.Count > 0 || AnySnapshotChoice)
        {
            double seconds = _lastWindowMs / 1000.0;
            rate = seconds <= 0 ? 0
                 : _allEntries.Where(e => _ticked.Contains(e) || _snapChosen.Contains(e) || _stackChosen.Contains(e))
                              .Sum(e => e.Count) / seconds;
        }
        return rate <= 0 ? double.PositiveInfinity : EstimateSeconds((long)TraceBufferMb << 20, rate);
    }

    /// <summary>The estimate for the choices now, the stack rings' share of the buffer included.</summary>
    private SnapEstimate CurrentEstimate()
        => EstimateSnapshots(ChosenRates(), (long)SnapshotBufferMb << 20, SnapshotPerFuncPerSec, SnapshotTotalPerSec,
                             _stackChosen.Count);

    public string SnapshotEstimate
    {
        get
        {
            if (!AnySnapshotChoice) return "";
            // Stacks alone: this line weighs parameter copies, so all it has to say is the DLL's refusal.
            if (_snapChosen.Count == 0)
            {
                var s = CurrentEstimate();
                return s.TooSmall ? Say("str.LF.Snap.TooSmall", s.SlotsPerRing) : "";
            }
            if (_lastWindowMs <= 0) return StringLookup("str.LF.Snap.EstimateNone");
            var e = CurrentEstimate();
            if (e.TooSmall) return Say("str.LF.Snap.TooSmall", e.SlotsPerRing);
            return Say("str.LF.Snap.Estimate", Math.Round(e.CallsPerSec), Math.Round(e.AdmittedPerSec),
                              Math.Round(e.MbPerMinute, 1), e.CallsKept, e.Busiest,
                              double.IsInfinity(e.BusiestSeconds) ? "-" : Math.Round(e.BusiestSeconds).ToString(CultureInfo.InvariantCulture));
        }
    }

    /// <summary>Orange when the busiest choice keeps less time than the trace does, or the buffer is too small.</summary>
    public bool SnapshotEstimateWarn => AnySnapshotChoice && SnapshotWarns(CurrentEstimate());

    /// <summary><see cref="SnapshotEstimateWarn"/> for an estimate already made, so a reader that shows the estimate too
    /// makes it once.</summary>
    private bool SnapshotWarns(SnapEstimate e)
    {
        if (!AnySnapshotChoice) return false;
        if (_snapChosen.Count == 0) return e.TooSmall;
        if (_lastWindowMs <= 0) return false;
        return e.TooSmall || e.BusiestSeconds < TraceSecondsForComparison();
    }

    /// <summary>The grey note: what the budget would skip.</summary>
    public string SnapshotBudgetNote
    {
        get
        {
            if (_snapChosen.Count == 0 || _lastWindowMs <= 0) return "";
            var e = CurrentEstimate();
            return e.SkippedPerSec >= 1
                ? Say("str.LF.Snap.BudgetNote", Math.Round(e.SkippedPerSec), SnapshotPerFuncPerSec, SnapshotTotalPerSec)
                : "";
        }
    }

    private void RaiseSnapshotEstimate()
    {
        OnPropertyChanged(nameof(SnapshotEstimate));
        OnPropertyChanged(nameof(SnapshotEstimateWarn));
        OnPropertyChanged(nameof(SnapshotBudgetNote));
    }

    // ---- [LIVEFUNCS-STEP3] What the stacks chosen would cost the game, from the last fetch's rates. The DLL's
    // budget is the guarantee; this is the advice, so a warning never refuses a Start.

    /// <summary>The threshold: above this much of the game's time a second the stack estimate turns orange. An eighth of
    /// a 60 fps frame, if every capture of the second landed in one, which the budget's first-calls window allows.</summary>
    internal const double StackWarnMsPerSec = 2.0;
    /// <summary>A capture's cost when no Stop has measured one: the plan's upper estimate. A real game's cost can fall
    /// on either side of it ([LIVEFUNCS-STEP3]), so the line says it is assumed.</summary>
    internal const double StackAssumedUsPerCapture = 10.0;

    /// <summary>The captures a second the budget lets through, and the milliseconds of the game's time they take.</summary>
    internal readonly record struct StackCost(double CapturesPerSec, double MsPerSec);

    /// <summary>Each chosen function's calls a second held to its own budget, their sum held to the total -- the
    /// DLL's per-ring and total budgets over one second -- and what that many captures cost at
    /// <paramref name="usPerCapture"/>. A function not called counts nothing.</summary>
    internal static StackCost EstimateStacks(IReadOnlyList<double> rates, int perFunc, int total, double usPerCapture)
    {
        double admitted = 0;
        foreach (double rate in rates) admitted += Math.Min(Math.Max(rate, 0), perFunc);
        double captures = Math.Min(admitted, Math.Max(total, 0));
        return new StackCost(captures, captures * usPerCapture / 1000.0);
    }

    /// <summary>The mean µs a capture took in a stopped trace (the DLL's own measurement); null when it took none.</summary>
    internal static double? MeanUsPerCapture(StackInfo? stack, ulong qpcFreq)
        => stack is { Captures: > 0 } s && qpcFreq > 0 ? (double)s.SpentTicks / s.Captures * 1e6 / qpcFreq : null;

    /// <summary>The last Stop's cost of a capture, when that recording took stacks. A recording that took none measured
    /// nothing, and a disconnect drops it: the next connection may be another game.</summary>
    private double? _stackUsMeasured;
    private double StackUsPerCapture => _stackUsMeasured ?? StackAssumedUsPerCapture;

    /// <summary>A chosen name's calls a second for the stack estimate. One holding an address the DLL left out as per-frame
    /// (Hide per-frame) ran every frame, more than any budget lets through, so EstimateStacks holds it to its own:
    /// counted from the page alone, it would read as not called, the dearest choice as the cheapest.</summary>
    private double StackRateOf(string name)
        => _stackChosen.AddressesOf(name).Any(_lastPerFrameAddrs.Contains) ? double.PositiveInfinity : LastRateOf(name);

    private List<double> StackRates() => _stackChosen.Names.Select(StackRateOf).ToList();

    private StackCost CurrentStackCost()
        => EstimateStacks(StackRates(), StackBudgetPerFunc, StackBudgetTotal, StackUsPerCapture);

    /// <summary>A chosen name the last page has no row of while it left recorded functions out: the cut keeps the highest
    /// counts, so the page cannot say such a function was not called.</summary>
    private bool StackChoiceCutFromPage
        => LastTruncated && _stackChosen.Names.Any(n => !_allEntries.Any(e => Key(e) == n));

    /// <summary>The stack estimate line, under the budget chosen. With no chosen function called last time there is no
    /// rate to weigh, so the line says so and gives the most the budget takes instead of an estimate of nothing; when the
    /// page left a choice out, it says that instead of "not called".</summary>
    public string StackEstimate
    {
        get
        {
            if (_stackChosen.Count == 0) return "";
            if (StackRates().All(r => r <= 0))
                return Say(StackChoiceCutFromPage ? "str.LF.Stack.EstimateNotShown" : "str.LF.Stack.EstimateNone",
                           StackBudgetTotal, StackBudgetPerFunc);
            var c = CurrentStackCost();
            return Say("str.LF.Stack.Estimate", c.CapturesPerSec, c.MsPerSec, StackUsPerCapture,
                       StringLookup(_stackUsMeasured.HasValue ? "str.LF.Stack.EstimateMeasured" : "str.LF.Stack.EstimateAssumed"));
        }
    }

    /// <summary>Orange above <see cref="StackWarnMsPerSec"/>: the estimate line, and the stack-cost warning with it.</summary>
    public bool StackEstimateWarn => _stackChosen.Count > 0 && StackWarns(CurrentStackCost());

    /// <summary><see cref="StackEstimateWarn"/> for a cost already weighed, so a reader that shows the cost too weighs it
    /// once.</summary>
    private bool StackWarns(StackCost c) => _stackChosen.Count > 0 && c.MsPerSec > StackWarnMsPerSec;

    public string StackEstimateTip => Say("str.Tip.LF.Stack.Estimate", StackWarnMsPerSec, StackAssumedUsPerCapture);

    private void RaiseStackEstimate()
    {
        OnPropertyChanged(nameof(StackEstimate));
        OnPropertyChanged(nameof(StackEstimateWarn));
    }

    /// <summary>The ticked functions, followed by name (Class::Func) with their name keys and the live addresses the
    /// last fetch saw ([LIVEFUNCS-STEP2]; the rules are FunctionTickSet's). A key is good only within the connection
    /// that fetched it: a disconnect clears the ticks, and the rows left on screen cannot be ticked until a fetch
    /// replaces them.</summary>
    private readonly FunctionTickSet _ticked = new();
    /// <summary>The rows on screen came from a connection that has since dropped: their addresses belong to a process
    /// that may be gone, so they cannot be ticked and do not make a Start with nothing ticked ask first.</summary>
    private bool _rowsFromEarlierConnection;
    /// <summary>The ticked functions as Class::Func, for this panel and the Call Trace tab's read-only copy.</summary>
    public ObservableCollection<string> TickedFunctions { get; } = new();
    /// <summary>Whether the rows on screen can be ticked: not while recording (a recording traces the ticks it started
    /// with), and not when they came from an earlier connection.</summary>
    public bool CanTick => !IsRecording && !_rowsFromEarlierConnection;
    partial void OnIsRecordingChanged(bool value)
    {
        OnPropertyChanged(nameof(CanTick));
        OnPropertyChanged(nameof(CanSnapshot));
    }
    public bool HasTickedFunctions => TickedFunctions.Count > 0;
    public string TickedCountText => Say("str.LF.Trace.TickedCount", TickedFunctions.Count);

    /// <summary>Asked before a traced Start with nothing ticked while there are rows to tick from. The view sets
    /// it; without one a Start that needs the question does not start.</summary>
    public Func<Task<bool>>? ConfirmTraceAllCalls { get; set; }
    /// <summary>Answered yes once in this session, so a later Start with nothing ticked runs at once. Cancel
    /// does not count as asked.</summary>
    private bool _traceAllConfirmed;

    /// <summary>[TRACE-UNLOADED-NAMES] Ticks the DLL left out at the last traced Start: unloaded since the fetch that
    /// showed them.</summary>
    internal int LastTickedDropped { get; private set; }

    /// <summary>The running recording asked for a trace (fixed at Start).</summary>
    private bool _recordingTrace;
    /// <summary>The trace's state after the last traced recording stopped; null before one, and once the trace is
    /// given back (the features went off) or dropped (a disconnect).</summary>
    public TraceInfo? LastTraceInfo { get; private set; }
    /// <summary>A traced recording stopped and its trace waits in the DLL: offer the Call Trace tab.</summary>
    [ObservableProperty] private bool _hasTraceToOpen;
    /// <summary>[LF-EXPOFF-TRACE] Open in Call Trace shows for a kept trace while the experimental features are on. Off,
    /// the Call Trace tab is hidden, and the button would show its content all the same: the opt-out bypassed. An
    /// untick gives a kept trace back to the game, so does a Stop whose reply lands while they are off, and a
    /// disconnect drops it with the client: no offer comes back from any of them.</summary>
    public bool CanOpenCallTrace => HasTraceToOpen && TraceAvailable;
    partial void OnHasTraceToOpenChanged(bool value) => OnPropertyChanged(nameof(CanOpenCallTrace));
    /// <summary>Raised by "Open in Call Trace"; the main window switches tabs and loads the trace.</summary>
    public event Action? NavigateToCallTrace;

    public LiveFuncsViewModel(IDumpService dump, ILoggingService log, IPlatformService? platform = null,
                              Helpers.AobMakerStatus? aobMaker = null, IExperimentalGate? experimentalGate = null)
    {
        _dump = dump;
        _log = log;
        _platform = platform;
        AobMaker = aobMaker ?? new Helpers.AobMakerStatus(null);
        _filterMemory = new KeywordSearchMemory(() => (FilterText, Results.Count > 0));
        _experimentalGate = experimentalGate;
        if (_experimentalGate != null)
            _experimentalGate.Changed += (_, _) =>
            {
                // [EXPOFF-TEARDOWN] No recording to stop when the features go off: the box that turns them off is on
                // the System tab, and leaving this tab for it stops a recording, traced or not (OnLeavingTab). What
                // that stop keeps of a trace is given back to the game at once [EXPOFF-ROUND3-PAUSED]: the tab it
                // waits for is hidden, and its buffer would hold game memory until the next Start or a disconnect. A
                // stop whose reply has not landed yet gives it back when it does (NoteStoppedTrace).
                if (!TraceAvailable && LastTraceInfo is { Allocated: true, Written: > 0 } kept) ReleaseKeptTrace(kept.Gen);
                OnPropertyChanged(nameof(TraceAvailable));
                OnPropertyChanged(nameof(CanOpenCallTrace));
                ComposeTraceStatus();
                RefreshAvailableMemory();
            };
        RefreshAvailableMemory();
    }

    partial void OnTraceBufferExponentChanged(int value)
    {
        int clamped = Math.Clamp(value, TraceBufferMinExponent, TraceBufferMaxExponent);
        if (clamped != value)
        {
            TraceBufferExponent = clamped;   // re-enters with the clamped value
            return;
        }
        OnPropertyChanged(nameof(TraceBufferMb));
        OnPropertyChanged(nameof(TraceBufferText));
        OnPropertyChanged(nameof(TraceEstimate));
        OnPropertyChanged(nameof(TraceGameMb));
        OnPropertyChanged(nameof(TraceUiPeakMb));
        OnPropertyChanged(nameof(TraceUiHeldMb));
        RefreshAvailableMemory();
        // The snapshot warning weighs the busiest choice against what the trace keeps, which the buffer sets.
        RaiseSnapshotEstimate();
    }

    /// <summary>Tick or untick a row for the trace. Not while recording: the ticks a recording traces are the ones
    /// it started with.</summary>
    [RelayCommand]
    private void ToggleTick(PeProfileEntry? row)
    {
        // [LIVEFUNCS-STEP2] A row with a name key ticks by name, unloaded or not: the DLL follows the name to wherever
        // the function loads next. A row without one (a DLL that predates keys) ticks by address: its address is all
        // the DLL can match, and an unloaded row's is dead.
        if (row == null || !CanTick || !Tickable(row)) return;
        bool tick = _ticked.Toggle(row, _allEntries);
        string key = Key(row);
        foreach (var e in _allEntries.Where(e => Key(e) == key)) e.IsTicked = tick && Tickable(e);
        row.IsTicked = tick;
        RefreshTickedList();
    }

    /// <summary>A row that can be followed by name, or by a live address.</summary>
    private static bool Tickable(PeProfileEntry e)
        => e.FnameKey != null || (!e.IsUnloaded && !string.IsNullOrEmpty(e.FuncAddr));

    [RelayCommand]
    private void ClearTicks()
    {
        if (IsRecording) return;
        _ticked.Clear();
        foreach (var e in _allEntries) e.IsTicked = false;
        RefreshTickedList();
    }

    /// <summary>Empties the table's three choice columns at once. It runs the two clears rather than a loop of its own,
    /// so whatever they bring up to date follows here too, and it is refused while recording because they are.</summary>
    [RelayCommand]
    private void ClearChoices()
    {
        ClearTicks();
        ClearSnapshots();
    }

    private void RefreshTickedList()
    {
        TickedFunctions.Clear();
        foreach (var k in _ticked.Names) TickedFunctions.Add(k);
        OnPropertyChanged(nameof(HasTickedFunctions));
        OnPropertyChanged(nameof(TickedCountText));
        // A ticked call is one the trace keeps, so the ticks move what the snapshot warning compares the choices with.
        RaiseSnapshotEstimate();
    }

    // ---- [LF-COMPACT-TOP] The capture settings fold under their header line, which then sums them up: with a stack
    // chosen they took most of the panel's height above the table.

    /// <summary>The capture settings folded to their header line. MainWindowViewModel keeps it in ui-options.json, and
    /// it starts unfolded, so a file from before it shows every setting. It hides controls and changes no setting, so it
    /// is not refused while recording.</summary>
    [ObservableProperty] private bool _captureSettingsCollapsed;

    partial void OnCaptureSettingsCollapsedChanged(bool value)
    {
        OnPropertyChanged(nameof(CaptureSettingsToggleText));
        // Nothing raises the summary while it is unfolded, so a change of the fold brings it up to date at once.
        RaiseCaptureSummary();
    }

    /// <summary>The header button's text, which says what pressing it does.</summary>
    public string CaptureSettingsToggleText
        => StringLookup(CaptureSettingsCollapsed ? "str.LF.Settings.Expand" : "str.LF.Settings.Collapse");

    [RelayCommand]
    private void ToggleCaptureSettings() => CaptureSettingsCollapsed = !CaptureSettingsCollapsed;

    /// <summary>What the folded header says is set, then the warnings of the lines folded away: folding hides no
    /// warning. The trace's part only with the experimental tabs, as the section shows it only then.</summary>
    public string CaptureSummary
    {
        get
        {
            var parts = new List<string> { Say("str.LF.Summary.Fetch", FetchLimit, MinCalls) };
            if (HidePerFrame) parts.Add(StringLookup("str.LF.Summary.HidePerFrame"));
            if (TraceAvailable)
            {
                parts.Add(TraceEnabled ? Say("str.LF.Summary.TraceOn", TraceBufferMb) : StringLookup("str.LF.Summary.TraceOff"));
                parts.Add(Say("str.LF.Summary.Choices", TickedFunctions.Count, SnapshotFunctions.Count, StackFunctions.Count));
                if (HasStackChoices)
                    parts.Add(Say("str.LF.Summary.StackBudget",
                                  StringLookup(StackBudgetLow ? "str.LF.Stack.Low" : "str.LF.Stack.Standard")));
                if (AnySnapshotChoice) parts.Add(Say("str.LF.Summary.SnapBuffer", SnapshotBufferMb));
                // Each estimate once: each walks every chosen name over the table's rows.
                var stack = CurrentStackCost();
                if (StackWarns(stack)) parts.Add(Say("str.LF.Summary.StackWarn", stack.MsPerSec));
                var snap = CurrentEstimate();
                if (SnapshotWarns(snap))
                    parts.Add(StringLookup(snap.TooSmall ? "str.LF.Summary.SnapTooSmall" : "str.LF.Summary.SnapWarn"));
                if (TraceMemoryOverAvailable) parts.Add(Say("str.LF.Summary.MemoryOver", MemText(_availableMb)));
                // The section's one line would make the summary several lines long; this keeps its warning, shortly.
                if (HasStackChoices) parts.Add(StringLookup("str.LF.Summary.StackRisk"));
            }
            // A separator, not a sentence: punctuation stays in code, like the panel's other joins.
            return string.Join(" · ", parts.Where(p => p.Length > 0));
        }
    }

    /// <summary>Orange whenever a line folded away would be, as the summary then carries its warning.</summary>
    public bool CaptureSummaryWarn
        => TraceAvailable && (StackEstimateWarn || SnapshotEstimateWarn || TraceMemoryOverAvailable);

    /// <summary>The names the summary's inputs are raised under. A summary left stale is wrong exactly when it is read,
    /// folded, so a setting added to the summary adds its name here.</summary>
    private static readonly HashSet<string> CaptureSummaryInputs = new(StringComparer.Ordinal)
    {
        nameof(FetchLimit), nameof(MinCalls), nameof(HidePerFrame), nameof(TraceAvailable), nameof(TraceEnabled),
        nameof(TraceBufferText), nameof(TickedCountText), nameof(SnapshotCountText), nameof(StackCountText),
        nameof(StackBudgetLow), nameof(SnapshotBufferText), nameof(StackEstimate), nameof(StackEstimateWarn),
        nameof(SnapshotEstimateWarn), nameof(TraceMemoryEstimate), nameof(TraceMemoryOverAvailable),
    };
    private static readonly PropertyChangedEventArgs CaptureSummaryChangedArgs = new(nameof(CaptureSummary));
    private static readonly PropertyChangedEventArgs CaptureSummaryWarnChangedArgs = new(nameof(CaptureSummaryWarn));

    /// <summary>How the summary's raise is put off to the end of the burst that moved its inputs: onto the UI thread's
    /// queue, behind the work in hand. A unit test has no UI thread to run it, so it hands in a queue it runs itself.</summary>
    internal Action<Action> PostCaptureSummaryRaise { get; set; } = static a => Avalonia.Threading.Dispatcher.UIThread.Post(a);

    /// <summary>A raise is posted and has not run yet: the rest of its burst needs no other.</summary>
    private bool _captureSummaryPosted;

    /// <summary>Raises the summary and its flag after any of their inputs, in one place rather than beside every raise
    /// of an input. Only while folded, as nothing shows them unfolded and every binding of them, hidden or not, builds
    /// them again on a raise; and once a burst: a choice click raises many of the inputs in turn, so the raise is posted
    /// when the first one moves and runs after the click's work.</summary>
    protected override void OnPropertyChanged(PropertyChangedEventArgs e)
    {
        base.OnPropertyChanged(e);
        if (!CaptureSettingsCollapsed || _captureSummaryPosted) return;
        if (e.PropertyName is { } name && CaptureSummaryInputs.Contains(name))
        {
            _captureSummaryPosted = true;
            PostCaptureSummaryRaise(RaisePostedCaptureSummary);
        }
    }

    private void RaisePostedCaptureSummary()
    {
        _captureSummaryPosted = false;
        // Unfolded since it was posted: nothing shows it now, and the next fold raises it.
        if (CaptureSettingsCollapsed) RaiseCaptureSummary();
    }

    private void RaiseCaptureSummary()
    {
        base.OnPropertyChanged(CaptureSummaryChangedArgs);
        base.OnPropertyChanged(CaptureSummaryWarnChangedArgs);
    }

    [RelayCommand]
    private void OpenCallTrace()
    {
        // [LF-EXPOFF-TRACE] Off, the Call Trace tab is hidden: switching to it would show it anyway.
        if (!TraceAvailable) return;
        NavigateToCallTrace?.Invoke();
    }

    /// <summary>What a Start asks of the trace, or null for a Start without one. Null too when the Start must not
    /// run, with <paramref name="refusal"/> set to the status string that says why.</summary>
    private async Task<TraceStartOptions?> TraceOptionsForStartAsync(Ref<string?> refusal)
    {
        if (!TraceAvailable || !TraceEnabled) return null;
        var ticked = _ticked.LiveAddresses().ToList();
        // [LIVEFUNCS-STEP2] By name, for a DLL that reads names; the live addresses ride along for one that does not.
        var named = _ticked.Named();
        // [TRACE-UNLOADED-NAMES] Ticked, but nothing to scope on: no name key, and every ticked function unloaded since
        // it fired. Not the nothing-ticked question -- the user did tick -- and never a trace of every call, the opposite
        // of what was asked.
        if (ticked.Count == 0 && named.Count == 0 && _ticked.Count > 0)
        {
            refusal.Value = "str.LF.Trace.TickedAllUnloaded";
            return null;
        }
        // Ask before tracing every call only when there is something to tick. The first recording, or any Start with no
        // row that can be ticked (none, or only unloaded ones without a key), records every call without asking. A
        // choice for parameters or a stack scopes the trace to the chosen calls, so it is no trace of every call either.
        if (_ticked.Count == 0 && !AnySnapshotChoice && _allEntries.Any(Tickable) && !_rowsFromEarlierConnection
            && !_traceAllConfirmed)
        {
            var confirm = ConfirmTraceAllCalls;
            if (confirm == null || !await confirm())
            {
                refusal.Value = "str.LF.Trace.StartCancelled";
                return null;
            }
            _traceAllConfirmed = true;
        }
        return new TraceStartOptions
        {
            Bytes = (long)TraceBufferMb << 20,
            Ticked = ticked,
            TickedNames = named,
            ExcludePerFrame = TraceExcludePerFrame,
            // [LIVEFUNCS-STEP3] Stacks ride in the snapshots object, so stacks alone send it with no parameter function.
            Snapshots = !AnySnapshotChoice ? null : new SnapshotStartOptions
            {
                Funcs = _snapChosen.Named(),
                Bytes = (long)SnapshotBufferMb << 20,
                PerRingPerSec = SnapshotPerFuncPerSec,
                TotalPerSec = SnapshotTotalPerSec,
                Stacks = _stackChosen.Count == 0 ? null : new StackStartOptions
                {
                    Funcs = _stackChosen.Named(),
                    Depth = StackDepth,
                    PerRingPerSec = StackBudgetPerFunc,
                    TotalPerSec = StackBudgetTotal,
                },
            },
        };
    }

    /// <summary>[LIVEFUNCS-STEP2] What a traced Start's status says it records: inside ticked functions (by name or by
    /// address), and outside them the chosen calls when <paramref name="armed"/>, the Start reply's trace, holds a
    /// ring for parameters or a stack; only the chosen calls; or every call, but for the per-frame functions
    /// <paramref name="armed"/> says were left out. Each takes the MB and
    /// <see cref="TraceStartCount"/>.</summary>
    internal static string TraceStartKey(TraceStartOptions trace, TraceInfo? armed = null)
        => trace.Ticked.Count > 0 || trace.TickedNames.Count > 0
             ? (armed?.Snap != null || armed?.Stack != null
                    ? "str.LF.Trace.RecordingTickedChosen" : "str.LF.Trace.RecordingTicked")
         : trace.Snapshots != null ? "str.LF.Trace.RecordingSnapOnly"
         : armed is { Excluded: > 0 } ? "str.LF.Trace.RecordingAllButPerFrame"
         : "str.LF.Trace.RecordingAll";

    /// <summary>[LIVEFUNCS-STEP3] The count <see cref="TraceStartKey"/>'s sentence takes: the ticked functions the trace
    /// runs inside, else the functions whose calls it records -- each once, whatever it was chosen for -- else the
    /// functions it leaves out.</summary>
    internal static int TraceStartCount(TraceStartOptions trace, TraceInfo? armed = null)
        => trace.TickedNames.Count > 0 ? trace.TickedNames.Count
         : trace.Ticked.Count > 0 ? trace.Ticked.Count
         : trace.Snapshots is { } s
             ? s.Funcs.Concat(s.Stacks?.Funcs ?? Array.Empty<NamedFunction>())
                      .Select(f => $"{f.ClassName}::{f.FuncName}").Distinct(StringComparer.Ordinal).Count()
         : armed?.Excluded ?? 0;

    /// <summary>[LIVEFUNCS-STEP2] The followed names the last Stop found never called: "not called", never "not loaded"
    /// -- the DLL sees calls, not loads. Shown here and in the Call Trace tab's copy.</summary>
    public ObservableCollection<string> NotCalledNames { get; } = new();
    public bool HasNotCalledNames => NotCalledNames.Count > 0;
    public string NotCalledText => Say("str.LF.Trace.NotCalled", string.Join(", ", NotCalledNames));

    private void NoteNotCalled(TraceInfo? info)
    {
        NotCalledNames.Clear();
        if (info != null)
            foreach (var f in info.Followed.Where(f => f.NotCalled)
                                           .Select(f => $"{f.ClassName}::{f.FuncName}").Distinct().OrderBy(n => n, StringComparer.Ordinal))
                NotCalledNames.Add(f);
        OnPropertyChanged(nameof(HasNotCalledNames));
        OnPropertyChanged(nameof(NotCalledText));
    }

    /// <summary>A box for an out-value an async method can set.</summary>
    private sealed class Ref<T> { public T Value = default!; }

    partial void OnFilterTextChanged(string value)
    {
        ApplyFilter();
        _filterMemory.Schedule(value);
    }
    partial void OnDiffModeChanged(bool value)
    {
        OnPropertyChanged(nameof(BaselineStatusVisible));
        ApplyDiffAndFilter();
    }
    partial void OnEarliestFirstChanged(bool value) => ApplyDiffAndFilter();
    partial void OnNewChangedOnlyChanged(bool value) => ApplyFilter();
    partial void OnHideWidgetsChanged(bool value) => ApplyFilter();
    partial void OnHideEventsChanged(bool value) => ApplyFilter();
    partial void OnPeriodicOnlyChanged(bool value) => ApplyFilter();

    partial void OnFetchLimitExponentChanged(int value)
    {
        int clamped = Math.Clamp(value, FetchLimitMinExponent, FetchLimitMaxExponent);
        if (clamped != value)
        {
            FetchLimitExponent = clamped;   // re-enters with the clamped value, which raises FetchLimit
            return;
        }
        OnPropertyChanged(nameof(FetchLimit));
    }

    partial void OnMinCallsExponentChanged(int value)
    {
        int clamped = Math.Clamp(value, MinCallsMinExponent, MinCallsMaxExponent);
        if (clamped != value)
        {
            MinCallsExponent = clamped;   // re-enters with the clamped value, which raises MinCalls
            return;
        }
        OnPropertyChanged(nameof(MinCalls));
    }

    private static string Key(PeProfileEntry e) => $"{e.ClassName}::{e.FuncName}";

    /// <summary>Capture the current results as the baseline (idle reference) and turn
    /// on Diff mode. The next recording is then shown as new/increased vs this.</summary>
    [RelayCommand]
    private void SetBaseline()
    {
        if (_allEntries.Count == 0)
        {
            StatusText = "Record an idle window first (Start → wait → Stop), then Set Baseline.";
            return;
        }
        if (IsAnotherGame(_rowsGame, _game))
        {
            StatusText = StringLookup("str.LF.Baseline.RowsOtherGame");
            return;
        }
        _baselineGame = _rowsGame;
        // Max, not First: _allEntries is re-sorted in place by ApplyDiffAndFilter, and the
        // Earliest-first toggle orders it by FirstSeq rather than by count — so First() would make
        // the captured baseline value depend on a VIEW setting. Max is the highest count First()
        // would pick from a count-sorted list, independent of however the grid happens to be sorted.
        _baseline = _allEntries.GroupBy(Key).ToDictionary(g => g.Key, g => g.Max(x => x.Count));
        _baselineTruncated = LastTruncated;
        _baselineDistinct  = _lastDistinct - _lastPerFrameHidden;   // what it could have fetched; see LastTruncated
        _baselineCapHit    = LastCapHit;
        _baselineLimit     = _lastLimit;
        _baselinePerFrameEffective = _lastPerFrameEffective;
        _baselinePerFrameAddrs = new(_lastPerFrameAddrs, StringComparer.OrdinalIgnoreCase);
        // OnDiffModeChanged re-applies the diff only when DiffMode CHANGES; with diff already on, a new baseline
        // would leave every row's Delta / IsNew against the old one.
        if (DiffMode) ApplyDiffAndFilter();
        else DiffMode = true;   // OnDiffModeChanged applies it
        BaselineStatus = _baselineTruncated
            ? $"⚠ PARTIAL baseline: {_baseline.Count:N0} of {_baselineDistinct:N0} idle funcs "
              + "(the rest were not fetched). A row can show as NEW just for having "
              + "been below the cut — treat NEW as \"not in the idle top N\"."
              + (_baselineCapHit && BelowMaximum(_baselineLimit) ? " " + StringLookup("str.LF.Cap.BaselineRemedy") : "")
            : $"Baseline: {_baseline.Count} funcs. Now record the ACTION — new/increased rows float to the top.";
        StatusText = "Baseline set. Start → perform the action (open shop) → Stop.";
    }

    /// <summary>Drop the baseline and leave diff mode (back to raw count ranking).</summary>
    [RelayCommand]
    private void ClearBaseline()
    {
        _baseline = new();
        _baselineTruncated = false;
        _baselineDistinct  = 0;
        _baselineCapHit    = false;
        _baselineLimit     = 0;
        _baselinePerFrameEffective = false;
        _baselinePerFrameAddrs = new(StringComparer.OrdinalIgnoreCase);
        // With Diff already off, nothing else tells the line it has gone.
        OnPropertyChanged(nameof(BaselineStatusVisible));
        DiffMode = false;  // triggers ApplyDiffAndFilter
        BaselineStatus = "No baseline — record idle, then Set Baseline.";
    }

    /// <summary>Start recording. Forces the game-thread PE hook up first; if it
    /// couldn't install (vtable detection failed on this game), warns that counts
    /// will stay 0.</summary>
    [RelayCommand]
    private async Task StartAsync()
    {
        if (IsRecording) return;
        try
        {
            ClearError();
            IsBusy = true;
            // The stop sent on leaving the tab is answered first: this Start frees the trace that answer offers.
            await PendingAutoStop;
            var refusal = new Ref<string?>();
            var trace = await TraceOptionsForStartAsync(refusal);
            if (refusal.Value != null)
            {
                StatusText = StringLookup(refusal.Value);
                return;
            }
            if (trace != null) RefreshAvailableMemory();
            // Chosen, but the trace is off: a plain recording, and it says nothing was taken -- of each kind chosen.
            string snapNote = trace != null || !TraceAvailable ? ""
                : string.Join(" ", new[]
                  {
                      _snapChosen.Count > 0 ? StringLookup("str.LF.Snap.NeedsTrace") : "",
                      _stackChosen.Count > 0 ? StringLookup("str.LF.Stack.NeedsTrace") : "",
                  }.Where(s => s.Length > 0));
            // Any Start gives up the previous trace: the DLL frees it before it tries a new buffer, so even a refused
            // Start leaves nothing to open.
            HasTraceToOpen = false;
            LastTraceInfo = null;
            var start = trace == null ? await _dump.PeProfileStartAsync() : await _dump.PeProfileStartAsync(trace);
            // [LIVEFUNCS-STEP2] A DLL that predates names answers without trace.names: it ignored them and traces the
            // addresses alone, or every call -- not what was asked. Stop it and give the game its memory back.
            if (trace != null && (trace.TickedNames.Count > 0 || trace.Snapshots != null) && start.Trace is { } armed
                && armed.Names == null)
            {
                var stopped = await _dump.PeProfileStopWithTraceAsync();
                await _dump.PeTraceReleaseAsync(stopped?.Gen ?? armed.Gen);
                StatusText = StringLookup("str.LF.Trace.NamesNotSupported");
                _log.Warn("LivePEProfiler: the DLL ignored ticks by name; the recording was stopped and released");
                return;
            }
            // [LIVEFUNCS-STEP3] A DLL that predates stacks answers no names.stacks: it took none of them, so the recording
            // is not what was asked. Stop it and give the game its memory back. One that refused every stack choice
            // answers 0 and names them in Refused, and its recording stands. Neither sends trace.stack, so
            // its absence cannot tell the two apart.
            if (trace?.Snapshots?.Stacks != null && start.Trace is { Names: { Stacks: null } } unstacked)
            {
                var stopped = await _dump.PeProfileStopWithTraceAsync();
                await _dump.PeTraceReleaseAsync(stopped?.Gen ?? unstacked.Gen);
                StatusText = StringLookup("str.LF.Stack.NotArmed");
                _log.Warn("LivePEProfiler: the DLL took no native stacks; the recording was stopped and released");
                return;
            }
            _recordingFetchLimit = FetchLimit;
            _recordingHidePerFrame = HidePerFrame;
            _captureMinCalls = MinCalls;
            // Traced only when the DLL says it armed the trace: an older one ignores the request and records plain.
            _recordingTrace = trace != null && start.Trace != null;
            IsRecording = true;
            StatusText = start.HookActive
                ? "Recording… ALT-TAB to the game, perform the action (open shop / dash), then click Stop."
                : string.IsNullOrEmpty(start.Detail)
                    ? "No PE hook — counts stay 0. Change to another map/scene and Start again."
                    : start.Detail;   // self-contained reason from the DLL
            if (trace != null && start.HookActive)
            {
                StatusText += " " + (start.Trace == null ? StringLookup("str.LF.Trace.NotArmed")
                    : Say(TraceStartKey(trace, start.Trace), TraceBufferMb, TraceStartCount(trace, start.Trace)));
                // A stacks-only Start sends the snapshots object too; the parameter sentence is for parameters asked.
                if (trace.Snapshots is { Funcs.Count: > 0 })
                {
                    StatusText += " " + (start.Trace?.Snap == null ? StringLookup("str.LF.Snap.NotArmed")
                        : Say("str.LF.Snap.Recording", trace.Snapshots.Funcs.Count, SnapshotBufferMb));
                }
                // The functions the DLL armed for a stack; the Refused sentence counts any it refused.
                if (start.Trace?.Names?.Stacks is int stacks && stacks > 0)
                    StatusText += " " + Say("str.LF.Stack.Recording", stacks, start.Trace.Stack?.Depth ?? StackDepth);
                if (start.Trace?.Names is { Refused.Count: > 0 } names)
                    StatusText += " " + Say("str.LF.Snap.Refused", names.Refused.Count);
                LastTickedDropped = start.Trace?.TickedDropped ?? 0;
                if (LastTickedDropped > 0)
                    StatusText += " " + Say("str.LF.Trace.TickedDropped", LastTickedDropped);
                // A warning, never a refusal -- the memory is the user's call.
                if (start.Trace != null && TraceMemoryOverAvailable)
                    StatusText += " " + Say("str.LF.Trace.MemoryWarnStart", MemText(_availableMb));
            }
            if (snapNote.Length > 0) StatusText += " " + snapNote;
            _log.Info($"LivePEProfiler: start (hook_active={start.HookActive}, trace={(trace == null ? "off" : $"{TraceBufferMb} MB, {trace.Ticked.Count} ticked, {trace.TickedNames.Count} by name, {trace.Snapshots?.Funcs.Count ?? 0} chosen, {trace.Snapshots?.Stacks?.Funcs.Count ?? 0} for a stack, exclude_per_frame={trace.ExcludePerFrame}")})");
            if (_tabLeft && IsRecording) PendingAutoStop = AutoStopOnLeaveAsync();
        }
        catch (Exception ex)
        {
            SetError(ex);
            StatusText = "Start failed";
            _log.Error("LivePEProfiler start failed", ex);
        }
        finally { IsBusy = false; }
    }

    /// <summary>Stop recording, then immediately fetch + rank the fire-count table.</summary>
    [RelayCommand]
    private async Task StopAsync()
    {
        if (!IsRecording) return;
        bool traced = _recordingTrace;
        try
        {
            ClearError();
            IsBusy = true;
            var traceInfo = await _dump.PeProfileStopWithTraceAsync();
            _recordingTrace = false;
            bool clause = NoteStoppedTrace(traced, traceInfo);
            await FetchAndPopulateAsync();
            if (clause) ShowTraceClause(TraceStopNote());
        }
        catch (Exception ex)
        {
            SetError(ex);
            StatusText = "Stop failed";
            _log.Error("LivePEProfiler stop failed", ex);
        }
        // Clear the recording UI state even if the stop round-trip threw, so a failed
        // Stop doesn't leave the tab stuck "recording" (which would swallow Start).
        finally { IsBusy = false; IsRecording = false; _recordingTrace = false; }
    }

    /// <summary>What a stopped traced recording left in the DLL; offers the Call Trace tab when there is something
    /// to read.</summary>
    /// <returns>Whether the Stop's trace sentences belong on its line: not when its trace was given back as it
    /// landed.</returns>
    private bool NoteStoppedTrace(bool traced, TraceInfo? info)
    {
        // The stack estimate weighs the stacks with this Stop's cost alone: a recording that took none measured none.
        _stackUsMeasured = traced ? MeanUsPerCapture(info?.Stack, info?.QpcFreq ?? 0) : null;
        RaiseStackEstimate();
        if (!traced) return false;
        NoteNotCalled(info);
        // [EXPOFF-ROUND3-PAUSED] The reply can land after the features went off: leaving this tab for the System tab's
        // box sends the stop, and Linie's stop can wait seconds for the hooks to leave, so the untick may come first
        // and find nothing kept to give back. Its rule is applied here instead, so the order changes nothing.
        if (!TraceAvailable && info is { Allocated: true, Written: > 0 })
        {
            ReleaseKeptTrace(info.Gen);
            return false;
        }
        LastTraceInfo = info;
        HasTraceToOpen = info is { Allocated: true, Quiesced: true } && info.Written > 0;
        return true;
    }

    // ---- [LF-EXPOFF-TRACE] A Stop's trace sentences follow the experimental switch as Open in Call Trace does: they
    // send the user to the Call Trace tab, hidden while the features are off. Kept apart from the line they follow so a
    // flip can take them off and put them back; any other status replaces both.

    /// <summary>The last Stop's trace sentences; null once another status replaced that Stop's line, or a disconnect
    /// took the trace.</summary>
    private string? _traceClause;
    /// <summary>The Stop's line the sentences follow.</summary>
    private string _statusBeforeTraceClause = "";
    /// <summary>Set while <see cref="ComposeTraceStatus"/> writes the line, which is not another status.</summary>
    private bool _composingTraceStatus;

    partial void OnStatusTextChanged(string value)
    {
        if (!_composingTraceStatus) _traceClause = null;
    }

    /// <summary>Follows the status line just written with a Stop's trace sentences.</summary>
    private void ShowTraceClause(string clause)
    {
        _statusBeforeTraceClause = StatusText;
        _traceClause = clause;
        ComposeTraceStatus();
    }

    /// <summary>The Stop's line, with its trace sentences while the experimental features are on; nothing once another
    /// status replaced it.</summary>
    private void ComposeTraceStatus()
    {
        if (_traceClause == null) return;
        _composingTraceStatus = true;
        try { StatusText = TraceAvailable ? string.Join(' ', _statusBeforeTraceClause, _traceClause) : _statusBeforeTraceClause; }
        finally { _composingTraceStatus = false; }
    }

    private string TraceStopNote()
    {
        var i = LastTraceInfo;
        // No trace object at all is a DLL without the trace. One that wrote nothing is reported empty, and the DLL has
        // already given its ring back, so it reads as not allocated.
        if (i == null) return StringLookup("str.LF.Trace.NoneKept");
        if (i.Written == 0) return StringLookup("str.LF.Trace.Empty") + (HasNotCalledNames ? " " + NotCalledText : "");
        if (!i.Quiesced) return StringLookup("str.LF.Trace.NotQuiesced");
        if (!i.Allocated) return StringLookup("str.LF.Trace.NoneKept");
        string kept = i.FirstValid > 0
            ? Say("str.LF.Trace.KeptLast", i.Kept, i.Written)
            : Say("str.LF.Trace.KeptAll", i.Kept);
        // A stacks-only trace allocates the snapshot buffer with no parameter ring (design 3.2): no parameter sentence.
        if (i.Snap is { Rings: > 0 })
            kept += " " + Say("str.LF.Snap.StopNote", i.SnapRings.Sum(r => (long)(r.Written - r.FirstValid)),
                                     (long)(i.Snap.SkippedBudget + i.Snap.DroppedBudget));
        if (i.Stack is { Rings: > 0 } stack) kept += " " + StackStopNote(stack, i.QpcFreq);
        if (HasNotCalledNames) kept += " " + NotCalledText;
        return kept;
    }

    /// <summary>[LIVEFUNCS-STEP3] What the stacks took, what the budget left out, and what a capture cost: the
    /// DLL's own measurement, so the defaults can be weighed against the 2 ms a second the stack estimate warns
    /// above.</summary>
    private string StackStopNote(StackInfo s, ulong qpcFreq)
    {
        string note = Say("str.LF.Stack.StopNote", s.Captures, s.SkippedBudget + s.DroppedBudget, s.DroppedBudget);
        if (MeanUsPerCapture(s, qpcFreq) is double mean)
            note += " " + Say("str.LF.Stack.Cost", mean, (double)s.MaxTicks * 1e6 / qpcFreq);
        return note;
    }

    /// <summary>[EXTPR-539-540-2026-10-02] Save the rows on screen (what the filter, the check boxes and Min calls
    /// leave) to a JSON Lines file, in the order the game first called them (<see cref="Helpers.LiveFuncsJsonl"/>). Not while
    /// recording, when the table is still changing; the button is disabled then too. A peek's rows can outlive the
    /// recording (it can end without a final fetch), so the summary says when the rows came from one.</summary>
    [RelayCommand]
    private async Task SaveJsonlAsync()
    {
        if (IsRecording) return;
        if (_platform == null)
        {
            _log.Warn("LivePEProfiler: Save .jsonl has no save dialog in this host");
            return;
        }
        if (Results.Count == 0)
        {
            StatusText = StringLookup("str.LF.Save.Empty");
            return;
        }
        // Taken before the dialog: the rows saved are the rows on screen when Save was pressed.
        var rows = Results.ToList();
        bool diff = DiffMode && _baseline.Count > 0;
        var summary = new Helpers.LiveFuncsJsonl.Summary(
            rows.Count, _allEntries.Count, _lastDistinct, _lastTotalCalls, _lastLimit, _lastRecordingAtFetch,
            FilterText ?? "", HideWidgets, HideEvents, PeriodicOnly, _shownMinCalls,
            diff, NewChangedOnly, diff ? _baseline.Count : 0, diff && _baselineTruncated, diff ? _baselineDistinct : 0,
            DateTime.UtcNow, _lastPerFrameAsked, _lastPerFrameEffective ? _lastPerFrameHidden : null,
            diff && _baselinePerFrameEffective);
        try
        {
            ClearError();
            string defaultName = "live-funcs-" + DateTime.Now.ToString("yyyyMMdd-HHmmss", CultureInfo.InvariantCulture) + ".jsonl";
            string? path = await _platform.ShowSaveFileDialogAsync(defaultName, StringLookup("str.LF.Save.FileType"), ".jsonl");
            if (string.IsNullOrEmpty(path)) return;
            await File.WriteAllTextAsync(path, Helpers.LiveFuncsJsonl.Format(summary, rows),
                                         new UTF8Encoding(encoderShouldEmitUTF8Identifier: false));
            StatusText = Say("str.LF.Save.Done", rows.Count, path);
            _log.Info($"LivePEProfiler: saved {rows.Count} row(s) to {path}");
        }
        catch (Exception ex)
        {
            SetError(ex);
            StatusText = Say("str.LF.Save.Failed", ex.Message);
            _log.Error("LivePEProfiler save failed", ex);
        }
    }

    /// <summary>Re-fetch the current table without stopping — a live peek while
    /// recording, or a re-pull after Stop.</summary>
    [RelayCommand]
    private async Task RefreshAsync()
    {
        try
        {
            ClearError();
            IsBusy = true;
            await FetchAndPopulateAsync();
        }
        catch (Exception ex)
        {
            SetError(ex);
            StatusText = "Refresh failed";
            _log.Error("LivePEProfiler refresh failed", ex);
        }
        finally { IsBusy = false; }
    }

    private async Task FetchAndPopulateAsync()
    {
        int limit = IsRecording ? _recordingFetchLimit : FetchLimit;
        bool skipPerFrame = IsRecording ? _recordingHidePerFrame : HidePerFrame;
        var result = await _dump.PeProfileGetAsync(limit, skipPerFrame);
        _lastLimit    = limit;
        _lastPerFrameAsked     = skipPerFrame;
        _lastPerFrameEffective = skipPerFrame && result.PerFrameHidden.HasValue;
        _lastPerFrameHidden    = _lastPerFrameEffective ? result.PerFrameHidden!.Value : 0;
        _lastPerFrameAddrs     = new(_lastPerFrameEffective ? result.PerFrameFuncs : Array.Empty<string>(),
                                     StringComparer.OrdinalIgnoreCase);
        _allEntries   = result.Entries;
        _rowsGame     = _game;
        if (_rowsFromEarlierConnection)
        {
            _rowsFromEarlierConnection = false;
            OnPropertyChanged(nameof(CanTick));
            OnPropertyChanged(nameof(CanSnapshot));
        }
        // The ticks are kept by name (FunctionTickSet): the new rows carry them, a shown name takes their keys and
        // live addresses, and one this page does not show keeps what it had.
        _ticked.Refresh(_allEntries);
        foreach (var e in _allEntries) e.IsTicked = _ticked.Contains(e) && Tickable(e);
        _snapChosen.Refresh(_allEntries);
        foreach (var e in _allEntries) e.IsSnapChosen = _snapChosen.Contains(e) && e.CanChooseSnapshot;
        _stackChosen.Refresh(_allEntries);
        foreach (var e in _allEntries) e.IsStackChosen = _stackChosen.Contains(e) && e.CanChooseStack;
        if (result.WindowMs is > 0) _lastWindowMs = result.WindowMs.Value;
        if (result.WindowMs is > 0 && result.TotalCalls > 0)
        {
            _lastCallsPerSecond = result.TotalCalls / (result.WindowMs.Value / 1000.0);
            OnPropertyChanged(nameof(TraceEstimate));
        }
        _lastShown    = result.Entries.Count;
        _lastDistinct = result.DistinctFuncs;
        _lastTotalCalls = result.TotalCalls;
        _lastUnloaded = result.UnloadedFuncs ?? 0;
        _lastUnnamed  = result.UnnamedFuncs ?? 0;
        _lastRecordingAtFetch = result.Recording;
        _lastPageMinCount = result.Entries.Count > 0 ? result.Entries.Min(e => e.Count) : 0;
        // After the page's counts: the stack line reads whether this page was cut, and a binding reads it when told.
        RefreshSnapshotList();
        _shownMinCalls = _captureMinCalls;   // before the filter runs over the new rows
        ApplyDiffAndFilter();

        // House convention for surfacing a cap (SnapshotViewModel / SpcQueryViewModel).
        // Spelled out rather than "(capped at N)" because WHICH rows were cut is the
        // point here: the DLL keeps the highest counts, and the function this panel is
        // for has a low one.
        string trunc = LastTruncated
            ? $" (showing top {_lastShown:N0} of {_lastDistinct - _lastPerFrameHidden:N0} by count"
              + (LastPageRaiseHelps ? StringLookup("str.LF.Cap.MoreRows") : "") + ")"
            : "";

        bool diff = DiffMode && _baseline.Count > 0;
        if (result.DistinctFuncs == 0)
        {
            StatusText = "No UFunctions recorded. Was the game running (unpaused) during the window? "
              + "If it stayed 0, the PE hook may not be installed on this game.";
        }
        else if (diff)
        {
            int newCount = _allEntries.Count(e => e.IsNew);
            int increased = _allEntries.Count(e => !e.IsNew && e.Delta > 0);
            // A NEW row Min calls hid is counted above but not on screen, so the claim that the action's function
            // is among the NEW rows shown would point at a table that does not hold it.
            bool newRowHidden = _allEntries.Any(e => e.IsNew && e.Count < _shownMinCalls);
            // newCount/increased are counted over the PAGE, so they cannot be reported
            // against the pre-cap table size — "3 NEW of 900" invites reading 900 as the
            // population those 3 were selected from, when only the fetched page was examined.
            StatusText = $"vs baseline: {newCount} NEW + {increased} increased "
              + $"(of {_lastShown:N0} shown; {_lastDistinct:N0} recorded{PerFrameNote()}{UnloadedNote()}). "
              + (BaselinePerFrameMismatch ? StringLookup("str.LF.PerFrame.BaselineMismatch") + " " : "")
              + (_baselineTruncated || LastTruncated
                  ? "⚠ Capped fetch: NEW means \"not in the idle top N\", not \"did not fire while "
                    + "idle\" — a rare idle function below the cut also shows as NEW. "
                    + (RaiseFetchLimitHelps ? StringLookup("str.LF.Cap.DiffRaise") + " "
                       : LastCapHit || _baselineCapHit ? StringLookup("str.LF.Cap.DiffShorter") + " " : "")
                    + "The filter narrows only the rows already fetched."
                  : newRowHidden || BaselinePerFrameMismatch ? "" : "The action's function is almost certainly among the NEW rows at the top.");
        }
        else
        {
            StatusText = $"{result.DistinctFuncs:N0} distinct functions, {result.TotalCalls:N0} total calls"
              + PerFrameNote()
              + UnloadedNote()
              + trunc
              + (result.Recording ? " (still recording)" : "")
              + ". Tip: Set Baseline on an idle window, then re-record to isolate the action.";
        }
    }

    /// <summary>Compute per-row Δ vs the baseline (when Diff mode is on) + order the
    /// full set, then rebuild the filtered view. In diff mode, NEW functions rank
    /// first, then biggest increase, then rarest — so the action-specific function
    /// (which didn't fire while idle) surfaces at the top instead of drowning under
    /// per-frame Tick noise. Off, rows keep the DLL's count-desc ranking.</summary>
    private void ApplyDiffAndFilter()
    {
        bool diff = DiffMode && _baseline.Count > 0;
        foreach (var e in _allEntries)
        {
            if (diff)
            {
                if (_baseline.TryGetValue(Key(e), out var baseCount))
                {
                    e.IsNew = false;
                    e.Delta = e.Count - baseCount;
                }
                else if (_baselinePerFrameAddrs.Contains(e.FuncAddr))
                {
                    // Fired every frame while idle and was left out of the baseline: not new, and its idle count is
                    // unknown, so no increase is claimed either.
                    e.IsNew = false;
                    e.Delta = 0;
                }
                else { e.IsNew = true; e.Delta = e.Count; }
            }
            else { e.IsNew = false; e.Delta = 0; }
        }

        if (EarliestFirst)
        {
            // Causal order: earliest first-fire on top (FirstSeq 0 = unknown → sink last).
            _allEntries = _allEntries
                .OrderBy(e => e.FirstSeq <= 0 ? long.MaxValue : e.FirstSeq)
                .ToList();
        }
        else if (diff)
        {
            _allEntries = _allEntries.OrderByDescending(e => e.IsNew)
                                     .ThenByDescending(e => e.Delta)
                                     .ThenBy(e => e.Count)
                                     .ToList();
        }
        else
        {
            _allEntries = _allEntries.OrderByDescending(e => e.Count).ToList();
        }

        ApplyFilter();
    }

    /// <summary>Clear the fetched results + filter (does not touch a live recording).</summary>
    [RelayCommand]
    private void Clear()
    {
        _allEntries = new();
        // The tab-leave path (OnLeavingTab) flushes too; the Clear BUTTON is the one
        // reachable while the user is still looking at the matches their keyword
        // produced.
        _filterMemory.Flush();
        FilterText = "";
        Results.Clear();
        SelectedResult = null;
        StatusText = "Cleared.";
    }

    /// <summary>Rebuild <see cref="Results"/> from <see cref="_allEntries"/> applying
    /// the name filter (space = AND over func + class name, the shared filter
    /// semantics). Order is preserved (the DLL already ranked by count desc).</summary>
    private void ApplyFilter()
    {
        var terms = ObjectTreeFilter.SplitTerms(FilterText);
        bool diffNewOnly = DiffMode && _baseline.Count > 0 && NewChangedOnly;
        var rows = new List<PeProfileEntry>();
        foreach (var e in _allEntries)
        {
            // In diff mode, "New/changed only" hides the unchanged baseline noise.
            if (diffNewOnly && !(e.IsNew || e.Delta > 0)) continue;
            // Hide transient UI-widget methods so the persistent opener surfaces.
            if (HideWidgets && e.IsWidget) continue;
            // Hide event/delegate reactions so imperative callables surface.
            if (HideEvents && e.IsEventLike) continue;
            // Periodic-only: keep just the regular timer-like cadence functions.
            if (PeriodicOnly && !e.IsPeriodic) continue;
            // Min calls the rows were fetched under. No exemption for NEW rows: the default 1 hides nothing.
            if (e.Count < _shownMinCalls) continue;
            if (terms.Length > 0 &&
                !ObjectTreeFilter.MatchesAllTerms(terms, e.FuncName, e.ClassName))
            {
                continue;
            }
            rows.Add(e);
        }
        // Detach before rebuilding the selection-bound list; unchanged rows are not rebuilt.
        ResultsView.Update(Results, rows, () => SelectedResult = null, FilterText);
    }

    /// <summary>Per-row "Live" action: open this function on a live object of its class or a
    /// subclass in Live Walker (MainWindow does the lookup → walk handoff).</summary>
    [RelayCommand]
    private void OpenInLiveWalker(PeProfileEntry? row)
    {
        if (row == null || string.IsNullOrEmpty(row.ClassName)) return;
        NavigateToFunction?.Invoke(row.ClassName, row.FuncName);
    }

    /// <summary>Per-row "Name" action: copy the function name to the clipboard.</summary>
    [RelayCommand]
    private async Task CopyFuncNameAsync(PeProfileEntry? row)
    {
        if (row == null || string.IsNullOrEmpty(row.FuncName)) return;
        var handler = RequestCopyText;
        bool copied = handler is not null && await handler(row.FuncName);
        StatusText = copied
            ? $"Copied function name: {row.FuncName}"
            : $"Could not copy '{row.FuncName}' -- the clipboard refused the write.";
    }

    /// <summary>[AOBM-FUNC-DISASM] The function that fired, in CE's disassembler, plus a record to right-click.</summary>
    [RelayCommand]
    private async Task AsmFuncAsync(PeProfileEntry? row)
    {
        // [TRACE-UNLOADED-NAMES] An unloaded row's address is dead: nothing to disassemble, nothing to push to CE.
        if (row == null || row.IsUnloaded || string.IsNullOrEmpty(row.FuncAddr)) return;
        StatusText = await Helpers.AobMakerActions.DisassembleFunctionAsync(AobMaker, _dump, row.FuncAddr, row.FuncName, _log);
    }

    /// <summary>The Blueprint bytecode of the function that fired, as text.</summary>
    [RelayCommand]
    private async Task ShowFuncScriptAsync(PeProfileEntry? row)
    {
        // [TRACE-UNLOADED-NAMES] An unloaded row's address is dead: nothing to read there.
        if (row == null || row.IsUnloaded) return;
        await Views.FunctionScriptDialog.ShowForFunctionAsync(row.FuncName, row.FuncAddr, _dump, _platform);
    }

    /// <summary>Called when the Live Funcs tab is shown: the trace slider's memory line reads the free memory again.</summary>
    public void OnEnteringTab()
    {
        _tabLeft = false;
        RefreshAvailableMemory();
    }

    /// <summary>The tab was left and not come back to. A Start still being answered then has no tab to be stopped from,
    /// so it is stopped as soon as it answers.</summary>
    private bool _tabLeft;

    /// <summary>Called when the user navigates away from the Live Funcs tab. Flushes
    /// the keyword memory and auto-stops any live recording so a forgotten session
    /// doesn't keep the game thread taking the profile mutex on every PE call.</summary>
    public void OnLeavingTab()
    {
        _tabLeft = true;
        _filterMemory.Flush();
        if (IsRecording) PendingAutoStop = AutoStopOnLeaveAsync();
    }

    /// <summary>[LIVEFUNCS-TIMELINE-2026-10-04] The stop leaving the tab started; the Call Trace tab, opened by that
    /// same tab switch, waits for it before asking the DLL for the trace the stop finishes.</summary>
    public Task PendingAutoStop { get; private set; } = Task.CompletedTask;

    private async Task AutoStopOnLeaveAsync()
    {
        // Clear the UI state up-front (before the round-trip) so returning to the tab and
        // clicking Start inside the stop window isn't swallowed by StartAsync's guard.
        IsRecording = false;
        bool traced = _recordingTrace;
        _recordingTrace = false;
        bool clause = false;
        try
        {
            clause = NoteStoppedTrace(traced, await _dump.PeProfileStopWithTraceAsync());
        }
        catch (Exception ex) { _log.Error("LivePEProfiler auto-stop failed", ex); }
        StatusText = "Recording auto-stopped (left the tab). Re-open and Refresh to see counts.";
        // Only a stop that went through says anything about this recording's trace.
        if (clause) ShowTraceClause(TraceStopNote());
    }

    /// <summary>Reset the recording UI state on pipe disconnect. The DLL (Linie) already
    /// drops its recording when the client that started it leaves; this keeps the UI in sync so a reconnect
    /// doesn't show a stuck "recording" that swallows the next Start.</summary>
    public void ResetOnDisconnect()
    {
        if (IsRecording) IsRecording = false;
        // [LIVEFUNCS-TIMELINE-2026-10-04] The DLL dropped the trace with the client, and the ticks' addresses belong
        // to the process that is gone; so does the call rate the estimate came from.
        _recordingTrace = false;
        HasTraceToOpen = false;
        LastTraceInfo = null;
        NoteNotCalled(null);
        _ticked.Clear();
        foreach (var e in _allEntries) e.IsTicked = false;
        _rowsFromEarlierConnection = _allEntries.Count > 0;
        OnPropertyChanged(nameof(CanTick));
        OnPropertyChanged(nameof(CanSnapshot));
        RefreshTickedList();
        _snapChosen.Clear();
        _stackChosen.Clear();
        foreach (var e in _allEntries) { e.IsSnapChosen = false; e.IsStackChosen = false; }
        _stackPerFrameConfirmed = false;
        _stackUsMeasured = null;
        _lastWindowMs = 0;
        RefreshSnapshotList();
        _lastCallsPerSecond = 0;
        OnPropertyChanged(nameof(TraceEstimate));
        DropTraceClause();
    }

    /// <summary>The game of the session, of the rows on screen and of the baseline. Rows and baseline outlive a
    /// disconnect, so that a restart of the game can be compared with the run before it.</summary>
    private (string PeHash, string Module) _game, _rowsGame, _baselineGame;

    /// <summary>The PE hash tells two games with one exe name apart; the name decides when either side has no hash. An
    /// unknown side says nothing, so it is no reason to drop a baseline.</summary>
    private static bool IsAnotherGame((string PeHash, string Module) a, (string PeHash, string Module) b)
    {
        if (!string.IsNullOrEmpty(a.PeHash) && !string.IsNullOrEmpty(b.PeHash))
            return !string.Equals(a.PeHash, b.PeHash, StringComparison.OrdinalIgnoreCase);
        return !string.IsNullOrEmpty(a.Module) && !string.IsNullOrEmpty(b.Module)
            && !string.Equals(a.Module, b.Module, StringComparison.OrdinalIgnoreCase);
    }

    /// <summary>Tell the panel which game the session is on. A baseline of another game is dropped: every function
    /// would read as NEW or increased against it.</summary>
    public void SetEngineState(EngineState state)
    {
        _game = (state.PeHash, state.ModuleName);
        if (_baseline.Count == 0 || !IsAnotherGame(_baselineGame, _game)) return;
        ClearBaseline();
        StatusText = StringLookup("str.LF.Baseline.OtherGame");
    }

    /// <summary>[LF-EXPOFF-TRACE] The Stop's trace sentences go with the trace: left, they would send the user to a trace
    /// the DLL no longer holds, and turning the switch off and on again would compose them back. The Stop's own line stays.
    /// Cleared here rather than left to the status write, which raises nothing when the switch already took them
    /// off.</summary>
    private void DropTraceClause()
    {
        if (_traceClause == null) return;
        _traceClause = null;
        StatusText = _statusBeforeTraceClause;
    }

    /// <summary>[EXPOFF-ROUND3-PAUSED] The features are off over a trace the DLL keeps -- they went off over it, or its
    /// Stop's reply landed after they did: it is given back now, by its generation (so a newer recording is never
    /// freed), and its offer and sentences go with it, as at a disconnect.</summary>
    private void ReleaseKeptTrace(ulong gen)
    {
        HasTraceToOpen = false;
        LastTraceInfo = null;
        DropTraceClause();
        _ = ReleaseTraceAsync(gen);
    }

    private async Task ReleaseTraceAsync(ulong gen)
    {
        try { await _dump.PeTraceReleaseAsync(gen); }
        catch (Exception ex) { _log.Error("LivePEProfiler: giving the kept trace back on the experimental opt-out failed", ex); }
    }
}
