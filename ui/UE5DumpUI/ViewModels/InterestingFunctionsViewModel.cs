using System.Threading;
using System.Collections.ObjectModel;
using System.Linq;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using UE5DumpUI.Core;
using UE5DumpUI.Helpers;
using UE5DumpUI.Models;
using UE5DumpUI.Services;

namespace UE5DumpUI.ViewModels;

/// <summary>
/// ViewModel for the Interesting Functions Finder panel.
///
/// Workflow:
/// 1. User clicks Load -> DLL <c>list_all_functions</c> returns every
///    UFunction across every UClass (~50k for a big game).
/// 2. <see cref="KeywordScoringTable"/> scores + categorises each row
///    client-side. Cheap (~50k rows process in &lt;1s).
/// 3. UI displays rows sorted by FinalScore descending, filtered by
///    name substring, category chip, and (optional) "Show All" toggle
///    that bypasses the InterestingThreshold cutoff.
/// 4. Per-row actions: Open in LiveWalker on a live object of the class or a
///    subclass, else ClassStruct, and Copy AA Script
///    (Baked) -- shortcut into the same dialog that LiveWalker's
///    AA(Baked) button opens, fetching params on demand.
///
/// Cross-tab navigation events are fired up to MainWindowViewModel
/// which knows how to switch tabs + invoke the right commands on
/// LiveWalkerViewModel / ClassStructViewModel. Mirrors the
/// GameClassFilterViewModel pattern.
/// </summary>
public partial class InterestingFunctionsViewModel : ViewModelBase
{
    private readonly IDumpService _dump;
    private readonly ILoggingService _log;
    private readonly IAobMakerBridge? _aobMaker;
    private readonly IPlatformService? _platform;

    /// <summary>Cooldown between AOBMaker availability re-checks. The
    /// pipe connect attempt has a 2s timeout when CE isn't running, so
    /// without throttling rapid tab switches would stack 2s-blocking
    /// checks. Mirrors <see cref="LiveWalkerViewModel"/>'s pattern.</summary>
    private static readonly TimeSpan AobMakerCheckCooldown = TimeSpan.FromSeconds(5);
    /// <summary><see cref="Environment.TickCount64"/> at the last check, null before the first: on the wall clock a
    /// step back makes the time since the last check negative, and nothing re-checks until the clock catches up.
    /// [PROPSEARCH-FREEZE-STALE-AOBMAKER]</summary>
    private long? _lastAobMakerCheck;

    /// <summary>Full unfiltered list of scored rows. Filter operates
    /// against this and rebuilds <see cref="Results"/>.</summary>
    private List<ScoredFunctionRow> _allRows = new();

    /// <summary>Raw entries from the last Load — kept so the
    /// <see cref="GameplayActions"/> opt-in can re-score without a pipe
    /// round-trip (the entry set is unchanged; only the scoring differs).</summary>
    private IReadOnlyList<AllFunctionEntry> _entries = Array.Empty<AllFunctionEntry>();

    /// <summary>Which <see cref="GameplayActions"/> mode <see cref="_allRows"/>
    /// was actually scored with. The grid and the CheckBox can disagree because
    /// a toggle raised while a Load is in flight is dropped by
    /// <see cref="RescoreAsync"/>'s busy guard; comparing this against the live
    /// property is how the two are reconciled once the Load finishes.</summary>
    private bool _scoredWithGameplayActions;

    /// <summary>
    /// Which re-score is the newest. Bumped by every <see cref="RescoreAsync"/>, checked again
    /// after its scoring completes; a run that is no longer newest throws its rows away.
    ///
    /// <para><b>Why this exists.</b> Two re-scores can be in flight at once — the setter starts one
    /// per toggle, and <see cref="LoadAsync"/> starts another to reconcile a toggle that arrived
    /// while it was busy. Each captures <c>GameplayActions</c>, then suspends on
    /// <c>Task.Run(ScoreEntries)</c>. Without this, whichever SCORING finishes last wins the write
    /// to <c>_allRows</c> — which is completion order, not request order. The UI thread serialises
    /// the continuations but does not reorder them, so this is not a test-only artefact.</para>
    ///
    /// <para>⚠ The failure it prevents is the WORST shape available here, and self-concealing:
    /// toggle on, let the load reconcile, toggle off — and if the first scoring lands last, the
    /// grid keeps the pack's rows while the CheckBox reads off AND
    /// <c>_scoredWithGameplayActions</c> reads off, so the mismatch the field exists to detect is
    /// invisible and nothing ever reconciles it: the CheckBox and the rows disagree permanently,
    /// until an untick+retick.</para>
    /// </summary>
    private int _rescoreGeneration;

    /// <summary>The re-score <see cref="LoadAsync"/> kicked off to reconcile a
    /// toggle that arrived while it was busy, or null when the modes already
    /// agreed. Exists purely as a test seam — production code never reads it.</summary>
    internal Task? PendingRescore { get; private set; }

    /// <summary>The re-score the <see cref="GameplayActions"/> setter kicked off.
    /// Exists purely as a test seam — production code never reads it.
    ///
    /// Deliberately SEPARATE from <see cref="PendingRescore"/>, which answers a
    /// different question ("did LoadAsync decide to reconcile?") and is asserted
    /// *null* by GameplayActions_ToggledTwiceWhileBusy_LeavesRowsAlone. One field
    /// with two writers would make that null ambiguous and break that test in the
    /// very interleaving it exists to pin.
    ///
    /// Why a seam at all: the setter is fire-and-forget, so a test that sets the
    /// property and then calls RescoreAsync() itself starts a SECOND re-score
    /// racing the first. Both end in ApplyFilter(), which Clear()s and refills
    /// Results, so the assertion can enumerate a half-rebuilt (or momentarily
    /// EMPTY) collection. Awaiting this instead is what makes the toggle path
    /// deterministic.</summary>
    internal Task? PendingToggleRescore { get; private set; }

    [ObservableProperty] private bool   _gameOnly = true;
    [ObservableProperty] private string _filterText = "";
    [ObservableProperty] private FunctionCategory? _categoryFilter; // null = All
    [ObservableProperty] private bool   _showAll;     // false = hide rows below threshold
    /// <summary>Opt-in (default OFF): fold the Gameplay-Action keyword pack
    /// (Dash/Interact/Open/Buy/Sell/Shop/Vendor/…) into scoring so
    /// character-control + shop verbs the cheat-oriented buckets omit can
    /// clear the threshold. Toggling re-scores the loaded set in place.</summary>
    [ObservableProperty] private bool   _gameplayActions;
    /// <summary>Opt-in filter (default OFF): show only functions that are
    /// BlueprintCallable or Exec. Gameplay/control/shop entry points are
    /// almost always one of these two (both flags survive cooking), so this
    /// hides native getters/setters/plumbing noise. Pure display filter —
    /// no re-score, no threshold change.</summary>
    [ObservableProperty] private bool   _callableOnly;
    [ObservableProperty] private bool   _isLoading;
    [ObservableProperty] private string _statusText = "Click Load to scan all UFunctions";
    [ObservableProperty] private ObservableCollection<ScoredFunctionRow> _results = new();
    /// <summary>Keeps the Results grid's selection and scroll position across filter edits
    /// [KEYWORD-BOX-VIEW-KEEP]; the panel attaches the grid to it.</summary>
    public FilterViewKeeper ResultsView { get; } = new();
    [ObservableProperty] private ScoredFunctionRow? _selectedResult;
    [ObservableProperty] private bool _isXrefBatchRunning;

    /// <summary>True when the AOBMaker CE Plugin pipe responded to the
    /// last availability check. Defaults true so the UI doesn't gray
    /// out before we've had a chance to probe; first
    /// <see cref="CheckAobMakerAsync"/> on Load updates it.</summary>
    [ObservableProperty] private bool _isAobMakerAvailable = true;

    // Static category list used by the chip dropdown (in chip-display order).
    public IReadOnlyList<FunctionCategory?> CategoryOptions { get; } = new FunctionCategory?[]
    {
        null,                          // "All"
        FunctionCategory.Stats,
        FunctionCategory.Inventory,
        FunctionCategory.Movement,
        FunctionCategory.Combat,
        FunctionCategory.Utility,
        FunctionCategory.GameplayAction,
        FunctionCategory.Other,
    };

    // ------------------------------------------------------------------
    // Cross-tab navigation events. MainWindowViewModel subscribes and
    // routes to the right destination panel. Two events:
    //
    // - NavigateToFunction(className, funcName): try to find a live
    //   object of `className` or a subclass; on hit, switch to LiveWalker
    //   tab + walk to instance + auto-scroll to `funcName` row. On
    //   miss, switch to ClassStruct tab + walk class metadata.
    // - RequestCopyBakedScript(className, funcName, classAddr): fetch full
    //   FunctionInfoModel via walk_functions, then open the Copy AA
    //   Script dialog (or fast-path no-arg generation). classAddr comes
    //   straight off the row (list_all_functions supplies it) so the
    //   handler never has to re-derive it from the CAPPED list_classes
    //   page, which would fail the whole action for any class past the
    //   cap.
    // ------------------------------------------------------------------

    public event Action<string, string>? NavigateToFunction;
    public event Action<string, string, string>? RequestCopyBakedScript;

    /// <summary>Raised by the per-row "inst" button to open the function's class
    /// in the Instance Finder tab. Payload = class name.</summary>
    public event Action<string>? NavigateToInstanceFinder;

    /// <summary>Raised to locate a live instance of the function's class within
    /// the GWorld object graph. Payload = class name (MainWindow asks find_live_instance for
    /// a live object of it, then runs the path search).</summary>
    public event Action<string>? LocateInGWorld;

    /// <summary>Engine-rooted counterpart of <see cref="LocateInGWorld"/> (path search
    /// rooted at the live UGameEngine). Payload = class name.</summary>
    public event Action<string>? LocateInGameEngine;

    /// <summary>Raised when the user clicks "Generate Cheat Table" on
    /// the multi-select toolbar. Subscribers (MainWindow) open the
    /// save dialog and write the payload — IO out of the VM keeps the
    /// command testable.</summary>
    public event Action<string /*defaultFileName*/, string /*ctXml*/>? RequestSaveCheatTable;

    /// <summary>
    /// Ask the host to put <c>text</c> on the clipboard. Returns whether it ACTUALLY
    /// arrived, so the raiser can decide what to claim.
    ///
    /// <para><b>Why this is <c>Func&lt;string, Task&lt;bool&gt;&gt;</c> and not
    /// <c>Action&lt;string&gt;</c>.</b> As an <c>Action</c> the handler would be an async
    /// lambda, i.e. effectively <c>async void</c>: <c>Invoke</c> returns at the first
    /// <c>await</c>, so the caller's <c>StatusText = "Copied ..."</c> would run BEFORE the
    /// copy was even attempted, and the bool the handler eventually got would have nowhere
    /// to go.</para>
    ///
    /// <para>⚠ A multicast <c>Func</c> returns only the LAST handler's value. Each of
    /// these events is wired exactly once, in <c>MainWindowViewModel</c>; a second
    /// subscriber would silently decide the answer for everyone.</para>
    /// </summary>
    public event Func<string, Task<bool>>? RequestCopyText;

    /// <summary>Client-side class-noise filter: hides ticked classes (UI widgets,
    /// sound, system components) from <see cref="Results"/>. Lives over the full
    /// <see cref="_allRows"/> set; ticking re-runs <see cref="ApplyFilter"/>.</summary>
    public ClassFacetFilter ClassFilter { get; }

    /// <summary>Live "N hidden by class filter" note (empty when nothing hidden) —
    /// lets the user tell an empty grid caused by a stale class exclusion from a
    /// genuine miss. Recomputed by <see cref="ApplyFilter"/>.</summary>
    [ObservableProperty] private string _classFilterNote = "";

    /// <summary>Per-session remembered filter keywords (LRU) surfaced as the
    /// filter box's AutoCompleteBox suggestions — see <see cref="KeywordSearchMemory"/>.</summary>
    private readonly KeywordSearchMemory _filterMemory;
    public ObservableCollection<string> FilterHistory => _filterMemory.History;

    public InterestingFunctionsViewModel(IDumpService dump, ILoggingService log,
                                          IAobMakerBridge? aobMaker = null,
                                          IPlatformService? platform = null)
    {
        _dump = dump;
        _log = log;
        _aobMaker = aobMaker;
        _platform = platform;
        _filterMemory = new KeywordSearchMemory(() => (FilterText, Results.Count > 0));
        ClassFilter = new ClassFacetFilter(ApplyFilter)
        {
            AutoDetectProvider = async names =>
                (await _dump.DetectNoiseClassesAsync(names))
                    .Select(n => (n.ClassName, n.IsNoise, n.Reason)).ToList(),
        };
    }

    /// <summary>Drop scored functions so a reconnect never shows rows (and live
    /// UClass* addresses) from the previous game. Client-side only.</summary>
    public void ClearOnDisconnect()
    {
        _session++;
        Interlocked.Increment(ref _rescoreGeneration);   // ...nor does a re-score still running
        _xrefBatchCts?.Cancel();
        _xrefBatchCts = null;   // a batch still unwinding writes nothing over what this clears
        _allRows = new List<ScoredFunctionRow>();
        _entries = Array.Empty<AllFunctionEntry>();
        _scoredWithGameplayActions = false;
        _lastScan = default;   // don't let a re-score quote the PREVIOUS game's scan
        SelectedResult = null;
        Results.Clear();
        ClassFilter.Reset();
        ClassFilterNote = "";
        StatusText = "Click Load to scan all UFunctions";
    }

    /// <summary>
    /// Reverse edge: "Props" row action — list the properties this function
    /// reads/writes (static bytecode scan). Opens a self-contained dialog
    /// (no tab impact).
    /// </summary>
    [RelayCommand]
    private async Task FindFuncPropsAsync(ScoredFunctionRow? row)
    {
        row ??= SelectedResult;
        if (row == null || string.IsNullOrEmpty(row.FuncAddr)) return;
        try
        {
            await Views.FunctionPropsDialog.ShowForFunctionAsync(
                row.FuncName, row.FuncAddr, _dump, _platform);
        }
        catch (Exception ex)
        {
            _log.Error($"FindFuncProps failed for {row.FuncName}", ex);
        }
    }

    /// <summary>"Script" row action: the function's Blueprint bytecode as text.</summary>
    [RelayCommand]
    private async Task ShowFuncScriptAsync(ScoredFunctionRow? row)
    {
        row ??= SelectedResult;
        if (row == null) return;
        await Views.FunctionScriptDialog.ShowForFunctionAsync(row.FuncName, row.FuncAddr, _dump, _platform);
    }

    // Props direction is cheap (one function's own bytecode per call), so warn
    // only past a high row count.
    private CancellationTokenSource? _xrefBatchCts;
    private const int XrefBatchWarnThreshold = 100;

    /// <summary>
    /// Batch "Props": run walk_function_props for the selected rows (or all
    /// current results if none selected) and write a compact "N · name1, name2"
    /// summary into each row's inline <see cref="ScoredFunctionRow.XrefInfo"/>
    /// cell — so the user sees the (often 0) result inline instead of opening
    /// the modal per row. Cancellable; only class-member fields are counted.
    /// </summary>
    [RelayCommand]
    private async Task BatchFindFuncPropsAsync(IList<ScoredFunctionRow>? selected)
    {
        var targets = (selected != null && selected.Count > 0)
            ? selected.ToList()
            : Results.ToList();
        if (targets.Count == 0) { StatusText = "No rows to scan — Load first."; return; }

        if (targets.Count > XrefBatchWarnThreshold)
        {
            var ok = await Views.ConfirmDialog.ShowAsync(
                "Batch: properties used",
                $"Analyse {targets.Count} functions? Each reads one function's own "
              + "bytecode (fast). Tip: select fewer rows first (Ctrl/Shift+click) to scope it.",
                confirmText: "Run");
            if (!ok) return;
        }

        var oldCts = _xrefBatchCts;          // dispose the prior run's CTS
        _xrefBatchCts = new CancellationTokenSource();
        oldCts?.Cancel();
        oldCts?.Dispose();
        var run = _xrefBatchCts;
        var ct = run.Token;
        // A disconnect takes the batch off the panel, whose rows are gone by then: it writes nothing there after that.
        bool OnPanel() => ReferenceEquals(_xrefBatchCts, run);
        IsXrefBatchRunning = true;
        int done = 0, withFields = 0, cached = 0, budgetTruncated = 0, notAnalysed = 0;
        try
        {
            foreach (var row in targets)
            {
                ct.ThrowIfCancellationRequested();
                // Skip rows already scanned (XrefInfo persists across filter changes
                // since the row instance is reused) — re-batch after a new filter only
                // does the newly-included, not-yet-done rows.
                if (!string.IsNullOrEmpty(row.XrefInfo) && row.XrefInfo != XrefFormat.FailedCell) { cached++; continue; }
                if (string.IsNullOrEmpty(row.FuncAddr)) { row.XrefInfo = "—"; continue; }
                try
                {
                    var res = await _dump.WalkFunctionPropsAsync(row.FuncAddr, ct);
                    if (res.NotAnalysed)
                    {
                        // [W3-BATCH-METHOD] Nothing was looked at ("none" / "blueprint_no_script" /
                        // "bytecode_unreadable" -- see FunctionPropRefsResult.NotAnalysed), so a
                        // bare "0" would read as "analysed, touches no class fields". The single-function
                        // dialog says "NOTHING was analysed" too.
                        row.XrefInfo = PartialResultNotice.NotAnalysedCell;
                        notAnalysed++;
                    }
                    else
                    {
                        var fields = res.Props.Where(p => p.IsClassField).ToList();
                        // A partial result is marked per cell, as for the scan deadline:
                        // a disasm that stopped at its instruction budget yields a SHORT
                        // list, and a bare "0" then reads as "this function touches no class
                        // fields" — the conclusion the user acts on. Mark it.
                        var partial = res.BudgetHit ? PartialResultNotice.CellMarker : "";
                        if (fields.Count > 0)
                        {
                            withFields++;
                            var preview = string.Join(", ", fields.Take(2).Select(p => p.Name));
                            row.XrefInfo = (fields.Count > 2 ? $"{fields.Count} · {preview}, …"
                                                             : $"{fields.Count} · {preview}") + partial;
                        }
                        else row.XrefInfo = "0" + partial;
                        if (res.BudgetHit) budgetTruncated++;
                    }
                }
                catch (OperationCanceledException) { throw; }
                catch (Exception ex)
                {
                    row.XrefInfo = "—";
                    _log.Error($"Batch props failed for {row.FuncName}", ex);
                }
                done++;
                if ((done & 0x7) == 0 && OnPanel())
                    StatusText = $"Props: {done}/{targets.Count} scanned ({withFields} use class fields)…";
            }
            if (OnPanel()) StatusText = $"Props done: {withFields}/{targets.Count} use class fields"
                       + (cached > 0 ? $" ({cached} cached)." : ".")
                       + PartialResultNotice.BatchPartialClause(
                             budgetTruncated, targets.Count,
                             cause: "hit the disassembler's instruction budget")
                       + PartialResultNotice.BatchNotAnalysedClause(notAnalysed, targets.Count);
        }
        catch (OperationCanceledException) when (ct.IsCancellationRequested)
        {
            if (OnPanel()) StatusText = $"Props batch cancelled at {done}/{targets.Count}.";
        }
        catch (Exception ex)
        {
            // NOT a cancel. PipeClient distinguishes three causes:
            // a caller cancel carries OUR ct (caught above), a deliberate teardown
            // carries the client's own token, and an unexpected pipe death — the game
            // crashing, the DLL unloading — arrives as an IOException. A bare
            // `catch (OperationCanceledException)` would report all of them as
            // "Props batch cancelled at N/M", so a dead game would read as "you pressed
            // Cancel" and nothing would be logged at all.
            _log.Error("Batch props failed", ex);
            if (OnPanel()) StatusText = $"Props batch failed at {done}/{targets.Count}.";
        }
        finally { IsXrefBatchRunning = false; }
    }

    /// <summary>Cancel an in-flight batch Props run.</summary>
    [RelayCommand]
    private void CancelXrefBatch() => _xrefBatchCts?.Cancel();

    /// <summary>
    /// Per-row hint shown in the Notes column. Same value across every
    /// row in the current grid -- the column is per-row in the AXAML
    /// layout but the data is VM-level. When AOBMaker is unavailable
    /// the AA(B) shortcut still works (clipboard fallback) but the
    /// CE-side workflow is degraded; this surfaces that to the user
    /// without burying it in a tooltip.
    /// </summary>
    public string AobMakerNote => IsAobMakerAvailable
        ? ""
        // [R7-S7] Why the bridge is out of reach, in AobMakerUnavailable's sentence for the bridge's last failure
        // (a busy or refused pipe is not a missing plugin).
        : AobMakerUnavailable.Text(_aobMaker) + " — AA Script export will fall back to clipboard";

    /// <summary>[R7-S7] Publish a probe run elsewhere on the shared bridge, repainting the note even when the flag is
    /// unchanged -- the reason may have moved (absent -> busy).</summary>
    public void ApplyAobMakerProbe(bool available)
    {
        IsAobMakerAvailable = available;
        OnPropertyChanged(nameof(AobMakerNote));
        AobMakerProbed?.Invoke(available);
    }

    /// <summary>[PROPSEARCH-FREEZE-STALE-AOBMAKER] Every answer <see cref="ApplyAobMakerProbe"/> applies, changed or not,
    /// for the toolbar chip: the flag raises only on a change, and it starts "up", so the first probe after Cheat
    /// Engine came up reached nobody else.</summary>
    public event Action<bool>? AobMakerProbed;

    // Filter inputs all funnel into a single ApplyFilter pass. Each
    // partial method fires once per ObservableProperty change.
    partial void OnFilterTextChanged(string value)
    {
        ApplyFilter();
        _filterMemory.Schedule(value);
    }
    partial void OnCategoryFilterChanged(FunctionCategory? value) => ApplyFilter();
    partial void OnShowAllChanged(bool value)              => ApplyFilter();
    partial void OnCallableOnlyChanged(bool value)        => ApplyFilter();
    // Gameplay-Action opt-in changes per-row scores + categories, so a full
    // re-score (not just a re-filter) is needed. Fire-and-forget: the scoring
    // runs on a worker thread to keep the toggle responsive on large games.
    // The task is kept (rather than discarded into `_`) only so the VM tests can
    // await THIS re-score instead of starting a second one that races it.
    partial void OnGameplayActionsChanged(bool value)     => PendingToggleRescore = RescoreAsync();
    partial void OnIsAobMakerAvailableChanged(bool value)
        => OnPropertyChanged(nameof(AobMakerNote));

    /// <summary>
    /// Probe AOBMaker pipe and update <see cref="IsAobMakerAvailable"/>.
    /// Runs the bridge's CheckAvailabilityAsync (2s pipe-connect timeout
    /// when CE not running) so cheap to call on tab activation.
    /// </summary>
    public async Task CheckAobMakerAsync()
    {
        if (_aobMaker == null) { IsAobMakerAvailable = false; return; }
        _lastAobMakerCheck = Environment.TickCount64;
        bool ok;
        try
        {
            ok = await _aobMaker.CheckAvailabilityAsync();
        }
        catch
        {
            ok = false;
        }
        ApplyAobMakerProbe(ok);   // [R7-S7]
    }

    /// <summary>
    /// Fire-and-forget AOBMaker availability check with cooldown so
    /// rapid tab switches don't stack 2s-blocking pipe-connect attempts.
    /// Called from MainWindow's tab-switch handler.
    /// </summary>
    public void TryCheckAobMaker()
    {
        if (_aobMaker == null) return;
        if (_lastAobMakerCheck is long t
            && Environment.TickCount64 - t < (long)AobMakerCheckCooldown.TotalMilliseconds) return;
        _ = CheckAobMakerAsync();
    }

    /// <summary>Moved by a disconnect. A load that began before it writes nothing into the cleared panel: its reply is
    /// in, and the work on it runs on another thread.</summary>
    private int _session;

    [RelayCommand]
    private async Task LoadAsync()
    {
        int session = _session;
        try
        {
            ClearError();
            IsLoading = true;
            StatusText = "Loading all UFunctions (this can take 2-10s on large games)...";

            // [A4-GAMEONLY-ADVICE] The scan-time Game Only, captured before the await: the status line advises from
            // what this scan did, never from the live checkbox.
            bool gameOnly = GameOnly;
            var result = await _dump.ListAllFunctionsAsync(gameOnly: gameOnly);

            // Cache the raw entries so the Gameplay-Action opt-in can
            // re-score without re-fetching (see RescoreAsync).
            if (session != _session) return;
            _entries = result.Functions;
            bool includeActions = GameplayActions;

            // Score on the worker thread to keep the UI responsive when
            // the result set is in the tens-of-thousands range.
            _scoredWithGameplayActions = includeActions;
            var entries = _entries;
            var scored = await Task.Run(() => ScoreEntries(entries, includeActions));
            if (session != _session) return;
            _allRows = scored;

            // Keep the scan facts so RescoreAsync can rewrite the SAME status line
            // rather than leaving the previous scoring's numbers on screen.
            _lastScan = new LoadScanFacts(result.Total, result.ScannedClasses,
                                          result.ClassesWithFunctions, result.ScannedObjects,
                                          result.Truncated, result.Aborted, result.Limit, GameOnly: gameOnly);

            // Build the class histogram over the FULL scored set, then filter.
            // countsPartial: a capped/aborted walk makes the picker's per-class counts
            // a lower bound; the DLL's truncation marker for list_all_functions is what
            // says so.
            ClassFilter.Rebuild(_allRows.Select(r => r.ClassName),
                                countsPartial: _lastScan.IsPartial);
            ApplyFilter();

            StatusText = BuildStatusLine(_lastScan, CountAboveThreshold(_allRows));
            _log.Info($"ListAllFunctions: total={result.Total} classes={result.ScannedClasses} " +
                      $"contributed={result.ClassesWithFunctions} " +
                      $"interesting={CountAboveThreshold(_allRows)} (gameOnly={GameOnly}, " +
                      $"truncated={result.Truncated}, aborted={result.Aborted})");

            // Refresh AOBMaker state at end of load so the Notes column
            // reflects current connectivity. Fire-and-forget: this MUST NOT
            // be awaited. CheckAvailabilityAsync pays AobMakerBridgeService's
            // 2s pipe-connect timeout whenever CE isn't running -- the normal
            // state for this panel -- and awaiting it would hold IsLoading true
            // for those 2s AFTER the grid is painted and the final status
            // written, so the panel would look idle while RescoreAsync's
            // `if (IsLoading ...) return;` guard silently swallows every
            // Gameplay-Actions toggle. Dropping the Task is safe --
            // CheckAobMakerAsync swallows its own exceptions into
            // IsAobMakerAvailable = false.
            _ = CheckAobMakerAsync();
        }
        catch (Exception ex) when (session != _session)
        {
            _log.Info($"A load ended after its game did: {ex.Message}");
        }
        catch (Exception ex)
        {
            SetError(ex);
            StatusText = "Load failed";
            _log.Error("ListAllFunctions failed", ex);
        }
        finally
        {
            IsLoading = false;

            // Reconcile the toggle against what the rows were actually scored
            // with. Anything the user changed while IsLoading was true was
            // discarded by RescoreAsync's guard, and nothing else re-runs -- so
            // without this the grid stays scored for the OTHER mode forever and
            // the only recovery is untick+retick, which is not discoverable.
            //
            // Comparing the two values rather than latching a "something was
            // swallowed" bool is deliberate: it is direction-agnostic, and a
            // user who toggles twice inside the window lands back on the mode
            // already scored, which correctly does nothing.
            //
            // Fire-and-forget so the load command completes now; RescoreAsync
            // re-reads GameplayActions itself, so a further toggle is still
            // handled by the normal OnGameplayActionsChanged path. The task is
            // kept (rather than discarded into `_`) only so the VM tests can
            // await the reconciliation instead of calling RescoreAsync
            // themselves — calling it directly is the seam that let the
            // existing coverage pass straight through this defect.
            PendingRescore = (_entries.Count > 0 && GameplayActions != _scoredWithGameplayActions)
                ? RescoreAsync()
                : null;
        }
    }

    /// <summary>
    /// Score every entry with the given Gameplay-Action opt-in and return
    /// the rows sorted (score desc, then class, then func). Static + pure
    /// so both <see cref="LoadAsync"/> and the re-score-on-toggle path
    /// (<see cref="RescoreAsync"/>) share identical scoring + ordering.
    /// Intended to run on a worker thread (tens of thousands of rows).
    /// </summary>
    private static List<ScoredFunctionRow> ScoreEntries(
        IReadOnlyList<AllFunctionEntry> entries, bool includeGameplayActions)
    {
        var rows = new List<ScoredFunctionRow>(entries.Count);
        foreach (var entry in entries)
        {
            var s = KeywordScoringTable.Score(entry, includeGameplayActions);
            rows.Add(new ScoredFunctionRow
            {
                Entry       = entry,
                FinalScore  = s.FinalScore,
                Category    = s.Category,
                KeywordHits = s.KeywordHits,
                ClassBonus  = s.ClassBonus,
                FlagBonus   = s.FlagBonus,
            });
        }
        // Sort once after scoring; ApplyFilter preserves order without
        // re-sorting since it walks the pre-sorted list.
        rows.Sort((a, b) =>
        {
            int cmp = b.FinalScore.CompareTo(a.FinalScore);
            if (cmp != 0) return cmp;
            cmp = string.Compare(a.ClassName, b.ClassName, StringComparison.Ordinal);
            if (cmp != 0) return cmp;
            return string.Compare(a.FuncName, b.FuncName, StringComparison.Ordinal);
        });
        return rows;
    }

    /// <summary>
    /// Re-score the already-loaded entries with the current
    /// <see cref="GameplayActions"/> opt-in and rebuild the grid. Toggling
    /// the pack changes per-row scores + categories, so a full re-score is
    /// needed — but the entry set is unchanged, so the class-noise histogram
    /// is left intact (no re-fetch, no Rebuild). No-op before the first Load
    /// or while one is in flight (Load reads the current toggle itself).
    /// PRIVATE on purpose: every caller is inside this class, and a test that
    /// could reach it would start a second re-score racing the one the setter
    /// already began. Tests await <see cref="PendingToggleRescore"/> /
    /// <see cref="PendingRescore"/> — the task the VM itself decided to run.
    /// </summary>
    private async Task RescoreAsync()
    {
        if (IsLoading || _entries.Count == 0) return;
        var entries = _entries;
        bool includeActions = GameplayActions;
        int generation = Interlocked.Increment(ref _rescoreGeneration);

        var rows = await Task.Run(() => ScoreEntries(entries, includeActions));

        // A newer toggle started while this one was scoring, so these rows are already stale.
        // Drop them: publishing now would overwrite the newer result with the older mode and
        // leave the grid disagreeing with the CheckBox for good. See _rescoreGeneration.
        if (generation != Volatile.Read(ref _rescoreGeneration)) return;

        // Published together on purpose — `_scoredWithGameplayActions` means "what `_allRows` is
        // scored with", so it must not be moved ahead of the rows it describes: set before the
        // await, a superseded run would leave the field claiming a mode the rows had never been
        // scored in.
        _scoredWithGameplayActions = includeActions;
        _allRows = rows;
        ApplyFilter();
        // Re-scoring MOVES the threshold count — that is the entire point of the
        // Gameplay-Actions pack — so the status line must follow it, or the panel reports the
        // PREVIOUS mode's "above threshold: N" underneath the new grid.
        StatusText = BuildStatusLine(_lastScan, CountAboveThreshold(_allRows));
    }

    // ── Status line (shared by LoadAsync and RescoreAsync) ───────────────────

    /// <summary>Scan facts from the last <see cref="LoadAsync"/>, kept so a re-score
    /// can rebuild the identical sentence with only the score-derived number changed.
    /// Default (all zeros) before the first load, where <see cref="BuildStatusLine"/>
    /// is never called.</summary>
    private LoadScanFacts _lastScan;

    /// <summary>The <c>list_all_functions</c> facts the status line quotes. A record
    /// struct, so a re-score cannot accidentally quote HALF of a newer scan.</summary>
    internal readonly record struct LoadScanFacts(
        int Total, int ScannedClasses, int ClassesWithFunctions, int ScannedObjects,
        bool Truncated, bool Aborted, int Limit, bool GameOnly = false)
    {
        /// <summary>The DLL walk stopped early — the row count is a page, not the pool.</summary>
        public bool IsPartial => Truncated || Aborted;
    }

    internal static int CountAboveThreshold(IReadOnlyList<ScoredFunctionRow> rows)
    {
        int n = 0;
        foreach (var r in rows)
            if (r.FinalScore >= KeywordScoringTable.InterestingThreshold) n++;
        return n;
    }

    /// <summary>
    /// The panel's one status sentence. Pure + internal so both writers share it
    /// verbatim and so the truncation disclosure is unit-testable without a
    /// pipe: the walk is capped at <see cref="LoadScanFacts.Limit"/> rows, and without a
    /// marker "N functions across M classes" would read as a complete census of the game.
    /// </summary>
    internal static string BuildStatusLine(LoadScanFacts f, int interesting)
    {
        var capSuffix = f.Aborted
            ? PartialResultNotice.Cancelled()
            : f.Truncated
                ? PartialResultNotice.RowCap(f.Limit, "functions",
                      // [A4-GAMEONLY-ADVICE] Only while it was OFF, and by this panel's own label ("Game Only").
                      f.GameOnly ? "scan a narrower game"
                                 : "tick \"Game Only\" to skip engine classes, or scan a narrower game")
                : "";
        // "from M of N classes", not "across N classes": the second number is the
        // EXAMINED count, and read as provenance it overstates coverage wherever many
        // examined classes contribute no function. (FUNCDENOM-2026-08-26)
        return $"{f.Total:N0} functions from {f.ClassesWithFunctions:N0} of " +
               $"{f.ScannedClasses:N0} classes  " +
               $"({interesting:N0} above threshold {KeywordScoringTable.InterestingThreshold}, " +
               $"scanned {f.ScannedObjects:N0} objects){capSuffix}";
    }

    /// <summary>
    /// Rebuild <see cref="Results"/> from <see cref="_allRows"/> applying
    /// name + category + threshold filters. Order is preserved from the
    /// pre-sorted full list (Score desc, then Class, then Func) so the
    /// DataGrid doesn't need to re-sort.
    /// </summary>
    private void ApplyFilter()
    {
        // Space-separated terms are ANDed (each must hit FuncName or ClassName),
        // so "add money" narrows to entries matching both — the shared Object Tree
        // filter semantics. Cheat-table workflow: user usually remembers either
        // "AddMoney" or "PlayerInventory", and either term keeps both entry points.
        var terms      = ObjectTreeFilter.SplitTerms(FilterText);
        var cat        = CategoryFilter;
        var threshold  = ShowAll ? int.MinValue : KeywordScoringTable.InterestingThreshold;

        int hiddenByClass = 0;
        var callableOnly = CallableOnly;
        var rows = new List<ScoredFunctionRow>();
        foreach (var row in _allRows)
        {
            if (row.FinalScore < threshold) continue;
            if (cat.HasValue && row.Category != cat.Value) continue;
            // BlueprintCallable/Exec filter — gameplay/control/shop entry points
            // are almost always one of these; hides native getter/plumbing noise.
            if (callableOnly && !(row.IsBlueprintCallable || row.IsExec)) continue;
            if (terms.Length > 0 &&
                !ObjectTreeFilter.MatchesAllTerms(terms, row.FuncName, row.ClassName))
            {
                continue;
            }
            // Class-noise exclusion last, so the count reflects rows that would
            // otherwise be visible.
            if (ClassFilter.IsExcluded(row.ClassName)) { hiddenByClass++; continue; }
            rows.Add(row);
        }
        // Detach before rebuilding the selection-bound list; unchanged rows are not rebuilt.
        ResultsView.Update(Results, rows, () => SelectedResult = null, FilterText);
        ClassFilterNote = hiddenByClass > 0 ? $"{hiddenByClass} hidden by class filter" : "";
    }

    [RelayCommand]
    private void ClearFilters()
    {
        _filterMemory.Flush();   // commit a just-typed keyword before clearing the box
        FilterText      = "";
        CategoryFilter  = null;
        ShowAll         = false;
        CallableOnly    = false;
        // GameplayActions is a scoring MODE (re-scores the set), not a view
        // filter — left untouched so "Clear" doesn't silently re-score.
    }

    /// <summary>Per-row action: fire navigate event so MainWindow can
    /// try LiveWalker (a live object of the class or a subclass) or fall back to ClassStruct.</summary>
    [RelayCommand]
    private void OpenInLiveWalker(ScoredFunctionRow? row)
    {
        if (row == null) return;
        NavigateToFunction?.Invoke(row.ClassName, row.FuncName);
    }

    /// <summary>Per-row "inst" action: open this function's class in the
    /// Instance Finder tab (pre-fill the class name + run the search). Mirrors
    /// the Property Search / Value Search "inst" handoff.</summary>
    [RelayCommand]
    private void OpenInInstanceFinder(ScoredFunctionRow? row)
    {
        if (row == null || string.IsNullOrEmpty(row.ClassName)) return;
        NavigateToInstanceFinder?.Invoke(row.ClassName);
    }

    /// <summary>Locate a live instance of this function's class within the GWorld
    /// graph (parent mode — stops at the object that points to the instance).</summary>
    [RelayCommand]
    private void LocateRowInGWorld(ScoredFunctionRow? row)
    {
        if (row == null || string.IsNullOrEmpty(row.ClassName)) return;
        LocateInGWorld?.Invoke(row.ClassName);
    }

    /// <summary>Engine-rooted counterpart — not gated on IsGWorldAvailable (engine
    /// availability is independent of GWorld; the DLL reports no_engine via the banner).</summary>
    [RelayCommand]
    private void LocateRowInGameEngine(ScoredFunctionRow? row)
    {
        if (row == null || string.IsNullOrEmpty(row.ClassName)) return;
        LocateInGameEngine?.Invoke(row.ClassName);
    }

    /// <summary>Per-row action: shortcut into the Copy AA Script flow
    /// without going through LiveWalker first. MainWindow handler
    /// fetches the full FunctionInfoModel via walk_functions then
    /// opens InvokeParamDialog in CopyBakedScript mode.</summary>
    [RelayCommand]
    private void CopyAaScript(ScoredFunctionRow? row)
    {
        if (row == null) return;
        RequestCopyBakedScript?.Invoke(row.ClassName, row.FuncName, row.ClassAddr);
    }

    /// <summary>Per-row action: copy the function name (no class prefix)
    /// to the clipboard. MainWindow handler routes this through the
    /// platform service so AOT / clipboard fallback semantics live in
    /// one place. Bare name (not Class::Func) keeps it pasteable into
    /// CE script editors and grep workflows directly.</summary>
    [RelayCommand]
    private async Task CopyFunctionNameAsync(ScoredFunctionRow? row)
    {
        if (row == null) return;
        if (string.IsNullOrEmpty(row.FuncName)) return;
        var handler = RequestCopyText;
        bool copied = handler is not null && await handler(row.FuncName);
        StatusText = copied
            ? $"Copied function name: {row.FuncName}"
            : $"Could not copy '{row.FuncName}' -- the clipboard refused the write.";
    }

    /// <summary>[AOBM-FUNC-DISASM] This function's native code in CE's disassembler, plus a record to right-click.</summary>
    [RelayCommand]
    private async Task AsmRowAsync(ScoredFunctionRow? row)
    {
        if (_aobMaker == null || row == null || string.IsNullOrEmpty(row.FuncAddr)) return;
        StatusText = await AobMakerActions.DisassembleFunctionAsync(_aobMaker, _dump, row.FuncAddr, row.FuncName, _log);
        ApplyAobMakerProbe(_aobMaker.IsAvailable);
    }

    // ------------------------------------------------------------------
    // Multi-row batch: turn the user's current DataGrid selection into a
    // single CT file (one baked-invoke entry per row, grouped by
    // Category). For functions with parameters the BakedValues list is
    // intentionally empty — the generated script's helper zero-fills the
    // PARAMS buffer, and the user edits the baked PARAMS table in CE
    // before activating. The script header comment guides them.
    // ------------------------------------------------------------------

    /// <summary>Build the CT batch from <paramref name="selected"/>.
    /// Public + static for direct test coverage (no need to stand up
    /// the full VM to verify the row mapping).</summary>
    public static List<CheatTableRow> BuildRowsFromSelection(
        IEnumerable<ScoredFunctionRow> selected)
    {
        var rows = new List<CheatTableRow>();
        foreach (var sr in selected)
        {
            if (sr is null) continue;
            if (string.IsNullOrEmpty(sr.ClassName) || string.IsNullOrEmpty(sr.FuncName))
                continue;

            string desc = sr.NumParms == 0
                ? $"{sr.ClassName}::{sr.FuncName}()"
                : $"{sr.ClassName}::{sr.FuncName}  ({sr.ParamsLabel})  -- edit baked PARAMS in CE";

            rows.Add(new CtFunctionRow
            {
                Category    = KeywordScoringTable.CtGroupName(sr.Category),   // the CT's group, not the chip's label
                Description = desc,
                ClassName   = sr.ClassName,
                FuncName    = sr.FuncName,
                // The chain's end, which gates the mailbox slab, not the tail's ParmsSize the Params column shows.
                ParmsSize   = BakedScriptGenerator.BakedParmsSize(sr.Entry),
                // No baked values for batch entries -- user fills the
                // PARAMS table in CE per-row before activating. The
                // helper zero-fills the buffer so the script is safe
                // to enable accidentally (worst case = func runs with
                // all-zero args).
                BakedValues = Array.Empty<BakedParamValue>(),
            });
        }
        return rows;
    }

    /// <summary>"Generate Cheat Table from Selection" command. Same
    /// shape as the Interesting Properties sibling: VM stays IO-free,
    /// MainWindow handles the save dialog.</summary>
    [RelayCommand]
    private void GenerateCheatTable(IList<ScoredFunctionRow>? selected)
    {
        if (selected is null || selected.Count == 0)
        {
            StatusText = "Select at least one row first (Ctrl/Shift+click adds more).";
            return;
        }

        var rows = BuildRowsFromSelection(selected);
        if (rows.Count == 0)
        {
            StatusText = "Selection produced 0 valid rows — nothing to write.";
            return;
        }

        var now = DateTime.Now;
        string title = $"UE5CEDumper Interesting Functions — " +
                       $"{rows.Count} row{(rows.Count == 1 ? "" : "s")} " +
                       $"@ {now:yyyy-MM-dd HH:mm}";
        string ct = CheatTableBuilder.Build(title, rows);
        string defaultName = CheatTableBuilder.DefaultFileName(
            processName: "InterestingFunctions", now);

        StatusText = $"Generated {rows.Count} invoke entries " +
                     "(edit baked PARAMS in CE for funcs with arguments).";
        RequestSaveCheatTable?.Invoke(defaultName, ct);
    }
}
