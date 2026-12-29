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
/// ViewModel for the Interesting Properties Finder panel.
///
/// Pragmatic loading strategy: rather than add a new DLL command, the VM
/// issues N parallel <c>search_properties</c> calls — one per seed
/// keyword from <see cref="PropertyScoringTable.SeedQueries"/>. Each
/// call returns up to <see cref="PerQueryLimit"/> matches; results are
/// deduped client-side by (DefiningClassName, PropName, PropOffset),
/// scored, sorted, and filtered.
///
/// Trade-offs:
///   - Captures the ~80-95% of high-relevance hits without needing
///     a new pipe command (saves a DLL build + protocol change).
///   - Misses long-tail keywords not in the seed list. Iterate by
///     adding to <see cref="PropertyScoringTable.SeedQueries"/>.
///
/// The Unusual Location signal (LocalPlayer / GameViewportClient / HUD
/// / CheatManager) is the key reason this tab exists separate from
/// regular Property Search — it surfaces cheat-relevant fields that
/// live OUTSIDE the conventional Character/Pawn/PlayerState containers.
/// </summary>
public partial class InterestingPropertiesViewModel : ViewModelBase
{
    private readonly IDumpService _dump;
    private readonly ILoggingService _log;
    private readonly IPlatformService? _platform;

    /// <summary>How many matches each seed-query call asks for. Default
    /// 200 mirrors the existing PropertySearch tab's limit. Total
    /// pre-dedup is up to SeedQueries.Length * PerQueryLimit which is
    /// ~6000 entries — typically dedupes down to a few hundred to a
    /// few thousand.</summary>
    public const int PerQueryLimit = 200;

    private List<ScoredPropertyRow> _allRows = new();

    [ObservableProperty] private bool   _gameOnly = true;
    [ObservableProperty] private string _filterText = "";
    [ObservableProperty] private PropertyCategory? _categoryFilter; // null = All
    [ObservableProperty] private bool   _unusualOnly;  // ⚠ rows only
    [ObservableProperty] private bool   _showAll;      // bypass threshold
    [ObservableProperty] private bool   _isLoading;
    [ObservableProperty] private string _statusText = "Click Load to scan for interesting properties";
    [ObservableProperty] private ObservableCollection<ScoredPropertyRow> _results = new();
    /// <summary>Keeps the Results grid's selection and scroll position across filter edits
    /// [KEYWORD-BOX-VIEW-KEEP]; the panel attaches the grid to it.</summary>
    public FilterViewKeeper ResultsView { get; } = new();
    [ObservableProperty] private bool _isXrefBatchRunning;
    [ObservableProperty] private ScoredPropertyRow? _selectedResult;

    // Category dropdown values (in display order).
    public IReadOnlyList<PropertyCategory?> CategoryOptions { get; } = new PropertyCategory?[]
    {
        null,                              // "All"
        PropertyCategory.Stats,
        PropertyCategory.Combat,
        PropertyCategory.Resources,
        PropertyCategory.Movement,
        PropertyCategory.Utility,
        PropertyCategory.Timing,
        PropertyCategory.Other,
    };

    // ------------------------------------------------------------------
    // Cross-tab navigation events. MainWindow routes these to the right
    // destination.
    // ------------------------------------------------------------------

    public event Action<string, string>? NavigateToProperty;
    /// <summary>
    /// Ask the host to put <c>text</c> on the clipboard. Returns whether it ACTUALLY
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

    /// <summary>Raised by the per-row "inst" button to open the property's class
    /// in the Instance Finder tab. Payload = class name.</summary>
    public event Action<string>? NavigateToInstanceFinder;

    /// <summary>Raised to locate a live instance of the property's class within the
    /// GWorld object graph. Payload = class name (MainWindow asks find_live_instance
    /// for a live object of it, then runs the path search). Mirrors the
    /// Interesting Functions per-row 🌍 handoff.</summary>
    public event Action<string>? LocateInGWorld;

    /// <summary>Engine-rooted counterpart of <see cref="LocateInGWorld"/> (path search
    /// rooted at the live UGameEngine). Payload = class name.</summary>
    public event Action<string>? LocateInGameEngine;


    /// <summary>Raised to pivot the selected property in the experimental Class
    /// Pivot tab (className, propName, propOffset): the right-click handoff.</summary>
    public event Action<string, string, int>? NavigateToPivot;

    /// <summary>Gates the "Pivot this property" context-menu item — true only when
    /// the experimental Class Pivot tab is available (mirrors the gate).</summary>
    [ObservableProperty] private bool _pivotEnabled;

    /// <summary>Raised when the user clicks "Generate Cheat Table" on
    /// the multi-select toolbar. Subscribers (MainWindow) open the save
    /// dialog and write the payload — keeping IO out of the VM keeps it
    /// testable.</summary>
    public event Action<string /*defaultFileName*/, string /*ctXml*/>? RequestSaveCheatTable;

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

    public InterestingPropertiesViewModel(IDumpService dump, ILoggingService log,
                                          IPlatformService? platform = null)
    {
        _dump = dump;
        _log  = log;
        _platform = platform;
        ClassFilter = new ClassFacetFilter(ApplyFilter)
        {
            AutoDetectProvider = async names =>
                (await _dump.DetectNoiseClassesAsync(names))
                    .Select(n => (n.ClassName, n.IsNoise, n.Reason)).ToList(),
        };
        _filterMemory = new KeywordSearchMemory(() => (FilterText, Results.Count > 0));
    }

    /// <summary>Drop scored properties so a reconnect never shows rows (and live
    /// FProperty* addresses) from the previous game. Client-side only.</summary>
    public void ClearOnDisconnect()
    {
        _session++;
        _xrefBatchCts?.Cancel();
        _xrefBatchCts = null;   // a batch still unwinding writes nothing over what this clears
        _allRows = new List<ScoredPropertyRow>();
        SelectedResult = null;
        Results.Clear();
        ClassFilter.Reset();
        ClassFilterNote = "";
        StatusText = "Click Load to scan for interesting properties";
    }

    /// <summary>
    /// "Find functions using this field" — bridges the property scoring to the
    /// functions that actually reference the scored field (static bytecode
    /// xref). Opens the shared self-contained dialog (no tab impact).
    /// </summary>
    [RelayCommand]
    private async Task FindFieldXrefsAsync(ScoredPropertyRow? row)
    {
        row ??= SelectedResult;
        if (row == null || string.IsNullOrEmpty(row.Match.FieldAddr)) return;
        try
        {
            await Views.PropertyXrefDialog.ShowForFieldAsync(
                row.PropName, row.PropType, row.Match.FieldAddr, _dump, _platform);
        }
        catch (Exception ex)
        {
            _log.Error($"FindFieldXrefs failed for {row.PropName}", ex);
        }
    }

    // Find Funcs is the EXPENSIVE direction — each call is a full game-wide
    // bytecode sweep — so warn past a low row count and update progress per row.
    private CancellationTokenSource? _xrefBatchCts;

    /// <summary>Moved by a disconnect. A load that began before it writes nothing into the cleared panel: its reply is
    /// in, and the work on it runs on another thread.</summary>
    private int _session;

    /// <summary>
    /// Batch "Find Funcs": run find_property_xrefs for the selected rows (or all
    /// results if none selected) and write a compact "N · func1, func2" summary
    /// into each row's inline <see cref="ScoredPropertyRow.XrefInfo"/> cell.
    /// Cancellable; rows without a field address are skipped.
    /// </summary>
    [RelayCommand]
    private async Task BatchFindFuncsAsync(IList<ScoredPropertyRow>? selected)
    {
        var targets = ((selected != null && selected.Count > 0) ? selected : (IList<ScoredPropertyRow>)Results)
            .Where(r => !string.IsNullOrEmpty(r.Match.FieldAddr))
            .GroupBy(r => r.Match.FieldAddr).Select(g => g.ToList()).ToList();   // one property can have several rows
        if (targets.Count == 0) { StatusText = "No rows with a field address to scan."; return; }

        if (targets.Count > Constants.XrefBatchWarnThreshold)
        {
            var ok = await Views.ConfirmDialog.ShowAsync(
                "Batch: find functions",
                $"Scan {targets.Count} properties? Each runs a FULL game-wide bytecode "
              + "sweep (hundreds of ms each), so this can take a while. Tip: select fewer "
              + "rows first (Ctrl/Shift+click) to scope it.",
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
        int done = 0, withFuncs = 0, cached = 0, partial = 0, cappedRows = 0, xrefCap = 0;
        try
        {
            foreach (var rows in targets)
            {
                ct.ThrowIfCancellationRequested();
                // Skip rows already scanned (XrefInfo persists across filter changes) —
                // but NOT one whose previous sweep hit the deadline.
                if (rows.Find(r => !string.IsNullOrEmpty(r.XrefInfo) && !XrefFormat.IsPartialCell(r.XrefInfo)) is { } known)
                { rows.ForEach(r => r.XrefInfo = known.XrefInfo); cached++; continue; }
                try
                {
                    var res = await _dump.FindPropertyXrefsAsync(rows[0].Match.FieldAddr, true, 200, ct);
                    bool deadline = res.Scan?.DeadlineHit ?? false;   // a partial cell, re-scanned next batch
                    bool capped = res.Scan?.CapHit ?? false;           // [W3-XREF-CAP] its own cause
                    var info = XrefFormat.FunctionsSummary(res.Xrefs, deadline, capped);
                    rows.ForEach(r => r.XrefInfo = info);
                    if (res.Xrefs.Count > 0) withFuncs++;
                    if (deadline) partial++;
                    if (capped) { cappedRows++; xrefCap = res.Scan!.Cap; }
                }
                catch (OperationCanceledException) { throw; }
                catch (Exception ex)
                {
                    rows.ForEach(r => r.XrefInfo = XrefFormat.FailedCell);
                    _log.Error($"Batch Find Funcs failed for {rows[0].PropName}", ex);
                }
                done++;
                if (OnPanel()) StatusText = $"Find Funcs: {done}/{targets.Count} scanned ({withFuncs} referenced)…";
            }
            if (OnPanel()) StatusText = $"Find Funcs done: {withFuncs}/{targets.Count} referenced by a function"
                       + (cached > 0 ? $" ({cached} cached)." : ".")
                       + PartialResultNotice.BatchPartialClause(partial, targets.Count)
                       + PartialResultNotice.BatchCapClause(cappedRows, targets.Count, xrefCap);
        }
        catch (OperationCanceledException) when (ct.IsCancellationRequested)
        {
            if (OnPanel()) StatusText = $"Find Funcs cancelled at {done}/{targets.Count}.";
        }
        catch (Exception ex)
        {
            // NOT a cancel. PipeClient distinguishes three causes:
            // a caller cancel carries OUR ct (caught above), a deliberate teardown
            // carries the client's own token, and an unexpected pipe death — the game
            // crashing, the DLL unloading — arrives as an IOException. A bare
            // `catch (OperationCanceledException)` would report all of them as
            // "Find Funcs cancelled at N/M", so a dead game would read as "you pressed
            // Cancel" and nothing would be logged at all.
            _log.Error("Batch Find Funcs failed", ex);
            if (OnPanel()) StatusText = $"Find Funcs failed at {done}/{targets.Count}.";
        }
        finally { IsXrefBatchRunning = false; }
    }

    /// <summary>Cancel an in-flight batch Find Funcs run.</summary>
    [RelayCommand]
    private void CancelXrefBatch() => _xrefBatchCts?.Cancel();

    partial void OnFilterTextChanged(string value)
    {
        ApplyFilter();
        _filterMemory.Schedule(value);
    }
    partial void OnCategoryFilterChanged(PropertyCategory? value)   => ApplyFilter();
    partial void OnUnusualOnlyChanged(bool value)                   => ApplyFilter();
    partial void OnShowAllChanged(bool value)                       => ApplyFilter();

    /// <summary>
    /// Send ONE batched search_properties_batch call carrying all
    /// SeedQueries. DLL walks GObjects + class fields once and checks
    /// every property against every keyword, returning per-query result
    /// envelopes: one walk instead of one pipe round-trip per keyword.
    ///
    /// Progress is one-shot because there is no per-keyword loop on the
    /// wire. Status text just shows the single round-trip + scoring phase.
    /// </summary>
    [RelayCommand]
    private async Task LoadAsync()
    {
        int session = _session;
        try
        {
            ClearError();
            IsLoading = true;

            var queries = PropertyScoringTable.SeedQueries;
            StatusText = $"Walking GObjects with {queries.Length} keyword queries (single batched call)...";

            var batch = await _dump.SearchPropertiesBatchAsync(
                queries, types: null, gameOnly: GameOnly, limitPerQuery: PerQueryLimit);

            if (session != _session) return;
            StatusText = $"Scoring + dedup ({batch.Total:N0} raw hits across " +
                         $"{batch.ScannedClasses:N0} classes)...";

            // Flatten the per-query envelopes into a single list for the
            // existing dedup/score loop; that loop dedupes by
            // (DefiningClassName, PropName, PropOffset) so per-query
            // duplicates (same field matched by multiple keywords)
            // collapse into one ScoredPropertyRow.
            var results = new PropertySearchResult[batch.PerQuery.Count];
            for (int i = 0; i < batch.PerQuery.Count; i++)
            {
                var env = batch.PerQuery[i];
                results[i] = new PropertySearchResult
                {
                    Total          = env.MatchCount,
                    ScannedClasses = batch.ScannedClasses,
                    ScannedObjects = batch.ScannedObjects,
                    Truncated      = env.Truncated,
                    Aborted        = batch.Aborted,
                    Results        = env.Results,
                };
            }

            // Score + dedup happens off the UI thread; on huge games the
            // pre-dedup set can hit ~6000 entries.
            var scored = await Task.Run(() =>
            {
                // Pass 1 — dedup by (defining class, prop name, offset). Keep
                // the first occurrence + its base ScoreResult; the seed-query
                // order isn't semantically meaningful so first-win is fine.
                var dedup = new Dictionary<(string, string, int),
                                           (PropertySearchMatch m, PropertyScoringTable.ScoreResult s)>();
                foreach (var r in results)
                {
                    if (r?.Results == null) continue;
                    foreach (var m in r.Results)
                    {
                        var key = (
                            string.IsNullOrEmpty(m.DefiningClassName) ? m.ClassName : m.DefiningClassName,
                            m.PropName,
                            m.PropOffset);
                        if (dedup.ContainsKey(key)) continue;
                        dedup[key] = (m, PropertyScoringTable.Score(m));
                    }
                }

                // Pass 2 — Current/Max stat-pair bonuses over the deduped set.
                // This needs cross-field context within a class (a lone Score
                // call can't see siblings), so it runs here, not in Score.
                var pairBonuses = PropertyScoringTable.ComputeStatPairBonuses(
                    dedup.Values.Select(v => v.m));

                // Pass 3 — materialise rows with the combined score.
                var rows = new List<ScoredPropertyRow>(dedup.Count);
                foreach (var kv in dedup)
                {
                    var (m, s) = kv.Value;
                    int pair = pairBonuses.TryGetValue(kv.Key, out var pb) ? pb : 0;
                    rows.Add(new ScoredPropertyRow
                    {
                        Match              = m,
                        FinalScore         = s.FinalScore + pair,
                        Category           = s.Category,
                        KeywordHits        = s.KeywordHits,
                        ClassBonus         = s.ClassBonus,
                        IsUnusualLocation  = s.IsUnusualLocation,
                        StructuralBonus    = s.StructuralBonus,
                        IsGasAttribute     = s.IsGasAttribute,
                        PairBonus          = pair,
                    });
                }

                rows.Sort((a, b) =>
                {
                    // Unusual hits float to the top within equal-score
                    // bands, then by score, then by class+prop for stable
                    // ordering.
                    int cmp = b.FinalScore.CompareTo(a.FinalScore);
                    if (cmp != 0) return cmp;
                    cmp = b.IsUnusualLocation.CompareTo(a.IsUnusualLocation);
                    if (cmp != 0) return cmp;
                    cmp = string.Compare(a.ClassName, b.ClassName, StringComparison.Ordinal);
                    if (cmp != 0) return cmp;
                    return string.Compare(a.PropName, b.PropName, StringComparison.Ordinal);
                });

                return rows;
            });
            if (session != _session) return;
            _allRows = scored;

            // Build the class histogram over the FULL deduped set, then filter.
            //
            // countsPartial: any capped seed query means the deduped set is a page, so
            // the picker's per-class counts are a lower bound. The same flags drive the
            // panel's own cap warning below; without them here the picker beside it
            // would imply a complete census.
            ClassFilter.Rebuild(_allRows.Select(r => r.ClassName),
                                countsPartial: batch.Aborted || batch.TruncatedQueries.Count > 0);
            ApplyFilter();

            int interesting = 0;
            int unusual = 0;
            foreach (var r in _allRows)
            {
                if (r.FinalScore >= PropertyScoringTable.InterestingThreshold) interesting++;
                if (r.IsUnusualLocation) unusual++;
            }

            // A capped sweep must SAY so. Without this the panel reports a row count that
            // reads as "this is the pool", the user filters it, does not find their field and
            // concludes it does not exist.
            var capped = batch.TruncatedQueries;
            var capSuffix = batch.Aborted
                ? PartialResultNotice.Cancelled()
                : capped.Count > 0
                    // Per-KEYWORD cap, so this one can't use PartialResultNotice.RowCap
                    // (which speaks about a single collector) — but it keeps the shared
                    // "⚠ STOPPED at the N-row cap — more X exist" vocabulary and em dash.
                    ? $"  ⚠ {capped.Count} of {queries.Length} keywords STOPPED at the " +
                      $"{PerQueryLimit:N0}-row cap ({string.Join(", ", capped.Take(3))}" +
                      $"{(capped.Count > 3 ? ", …" : "")}) — more matches exist"
                    : "";
            StatusText =
                $"{_allRows.Count:N0} unique properties  " +
                $"(threshold {PropertyScoringTable.InterestingThreshold}+: {interesting:N0}, " +
                $"⚠ unusual: {unusual:N0}){capSuffix}";
            _log.Info($"InterestingProperties load: queries={queries.Length} " +
                      $"unique={_allRows.Count} interesting={interesting} unusual={unusual} " +
                      $"(gameOnly={GameOnly})");
        }
        catch (Exception ex) when (session != _session)
        {
            _log.Info($"A load ended after its game did: {ex.Message}");
        }
        catch (Exception ex)
        {
            SetError(ex);
            StatusText = "Load failed";
            _log.Error("InterestingProperties load failed", ex);
        }
        finally
        {
            IsLoading = false;
        }
    }

    /// <summary>
    /// Rebuild <see cref="Results"/> from <see cref="_allRows"/> applying
    /// name + category + Unusual + threshold filters. Order preserved
    /// from the pre-sorted full list.
    /// </summary>
    private void ApplyFilter()
    {
        // Space-separated terms are ANDed (each must hit PropName or ClassName),
        // so "health max" narrows to entries matching both — the shared Object Tree
        // filter semantics.
        var terms      = ObjectTreeFilter.SplitTerms(FilterText);
        var cat        = CategoryFilter;
        var threshold  = ShowAll ? int.MinValue : PropertyScoringTable.InterestingThreshold;
        var unusualGate = UnusualOnly;

        int hiddenByClass = 0;
        var rows = new List<ScoredPropertyRow>();
        foreach (var row in _allRows)
        {
            if (row.FinalScore < threshold) continue;
            if (cat.HasValue && row.Category != cat.Value) continue;
            if (unusualGate && !row.IsUnusualLocation) continue;
            if (terms.Length > 0 &&
                !ObjectTreeFilter.MatchesAllTerms(terms, row.PropName, row.ClassName))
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
        FilterText     = "";
        CategoryFilter = null;
        UnusualOnly    = false;
        ShowAll        = false;
    }

    /// <summary>Per-row action: fire navigate event so MainWindow can
    /// open the property's owning class in Live Walker (or fall back
    /// to Class Struct if no live instance).</summary>
    [RelayCommand]
    private void OpenInLiveWalker(ScoredPropertyRow? row)
    {
        if (row == null) return;
        NavigateToProperty?.Invoke(row.ClassName, row.PropName);
    }

    /// <summary>Per-row "inst" action: open this property's class in the Instance
    /// Finder tab (pre-fill the class name + run the search). Mirrors the
    /// Property Search / Value Search "inst" handoff.</summary>
    [RelayCommand]
    private void OpenInInstanceFinder(ScoredPropertyRow? row)
    {
        if (row == null || string.IsNullOrEmpty(row.ClassName)) return;
        NavigateToInstanceFinder?.Invoke(row.ClassName);
    }

    /// <summary>Per-row 🌍 action: locate a live instance of this property's class
    /// within the GWorld graph (parent mode — stops at the object that points to the
    /// instance). MainWindow resolves the representative instance. Mirrors the
    /// Interesting Functions LocateRowInGWorld command.</summary>
    [RelayCommand]
    private void LocateRowInGWorld(ScoredPropertyRow? row)
    {
        if (row == null || string.IsNullOrEmpty(row.ClassName)) return;
        LocateInGWorld?.Invoke(row.ClassName);
    }

    /// <summary>Engine-rooted counterpart — not gated on IsGWorldAvailable (engine
    /// availability is independent of GWorld; the DLL reports no_engine via the banner).</summary>
    [RelayCommand]
    private void LocateRowInGameEngine(ScoredPropertyRow? row)
    {
        if (row == null || string.IsNullOrEmpty(row.ClassName)) return;
        LocateInGameEngine?.Invoke(row.ClassName);
    }

    /// <summary>Per-row action: pivot the property's class in the Class Pivot tab.</summary>
    [RelayCommand]
    private void PivotThis(ScoredPropertyRow? row)
    {
        row ??= SelectedResult;
        if (row == null || string.IsNullOrEmpty(row.ClassName)) return;
        NavigateToPivot?.Invoke(row.ClassName, row.PropName, row.PropOffset);
    }

    /// <summary>Per-row action: copy bare property name to clipboard.</summary>
    [RelayCommand]
    private async Task CopyPropertyNameAsync(ScoredPropertyRow? row)
    {
        if (row == null) return;
        if (string.IsNullOrEmpty(row.PropName)) return;
        var handler = RequestCopyText;
        bool copied = handler is not null && await handler(row.PropName);
        StatusText = copied
            ? $"Copied property name: {row.PropName}"
            : $"Could not copy '{row.PropName}' -- the clipboard refused the write.";
    }

    // ------------------------------------------------------------------
    // Multi-row batch: turn the user's current DataGrid selection into a
    // single CT file (one freeze entry per row, grouped by Category).
    // Rows whose UE type isn't freeze-supported (StructProperty,
    // ArrayProperty, etc.) are dropped from the batch with a status-
    // line warning rather than silently skipped.
    // ------------------------------------------------------------------

    /// <summary>Default Lua literal for a freeze CFG.value, chosen
    /// per UE type. Users edit this in CE before activating; the
    /// values here are "obvious cheat" placeholders (max-ish for
    /// numerics, true for bool).</summary>
    internal static string DefaultFreezeLiteral(string ueTypeName) => ueTypeName switch
    {
        "BoolProperty"    => "true",
        "ByteProperty"    => "255",
        "Int8Property"    => "99",
        "Int16Property"   => "9999",
        "UInt16Property"  => "9999",
        "IntProperty"     => "99999",
        "UInt32Property"  => "99999",
        "EnumProperty"    => "0",
        "Int64Property"   => "99999",
        "UInt64Property"  => "99999",
        "FloatProperty"   => "9999.0",
        "DoubleProperty"  => "9999.0",
        _                 => "0",
    };

    /// <summary>Build the CT batch from <paramref name="selected"/>. Public
    /// + static for direct test coverage (no need to stand up the full VM
    /// to verify the row mapping + skip-reason accounting).</summary>
    public static (
        List<CheatTableRow> rows,
        int skippedUnsupported,
        int skippedMissingOffset,
        int skippedUnresolvedBool,
        int arrayValuesLeftOut) BuildRowsFromSelection(
            IEnumerable<ScoredPropertyRow> selected)
    {
        var rows = new List<CheatTableRow>();
        int skippedUnsupported = 0;
        int skippedMissingOffset = 0;
        int skippedUnresolvedBool = 0;
        int arrayValuesLeftOut = 0;
        foreach (var sr in selected)
        {
            if (sr is null) continue;
            if (!FreezeScriptGenerator.IsTypeSupported(sr.PropType))
            {
                skippedUnsupported++;
                continue;
            }
            // PropOffset==0 is valid (root of a struct), but DefiningClassName
            // empty signals a malformed row from a partial pipe reply —
            // drop it rather than emit a broken script.
            string targetClass = string.IsNullOrEmpty(sr.DefiningClassName)
                ? sr.ClassName : sr.DefiningClassName;
            if (string.IsNullOrEmpty(targetClass))
            {
                skippedMissingOffset++;
                continue;
            }
            // An unresolved bool layout would be frozen with a whole-byte write over up to 7
            // packed siblings -- and the generator refuses it anyway. [BOOL-NATIVE-SEARCH]
            if (FreezeScriptGenerator.IsUnresolvedBool(sr.PropType, sr.BoolNative, sr.BoolFieldMask))
            {
                skippedUnresolvedBool++;
                continue;
            }

            // A record freezes one value, and the row of a fixed array stands for all it has.
            int values = Math.Clamp(sr.Match.ArrayDim, 1, Constants.MaxArrayValueRows);
            arrayValuesLeftOut += Math.Max(sr.Match.ArrayDim - values, 0);
            for (int i = 0; i < values; i++)
            {
                string name = sr.Match.ArrayDim > 1 ? $"{sr.PropName}[{i}]" : sr.PropName;
                var fp = new FreezeScriptParams
                {
                    ClassName       = targetClass,
                    PropertyName    = name,
                    PropertyOffset  = sr.PropOffset + i * sr.PropSize,
                    UeTypeName      = sr.PropType,
                    PropertySize    = sr.PropSize,
                    BoolFieldMask   = sr.BoolFieldMask,
                    BoolNative      = sr.BoolNative,
                    ValueLiteral    = DefaultFreezeLiteral(sr.PropType),
                };
                string desc = targetClass == sr.ClassName
                    ? $"{sr.ClassName}::{name}"
                    : $"{sr.ClassName}::{name} (defined on {sr.DefiningClassName})";
                rows.Add(new CtPropertyRow
                {
                    Category     = PropertyScoringTable.CtGroupName(sr.Category),   // the CT's group, not the chip's label
                    Description  = desc,
                    FreezeParams = fp,
                });
            }
        }
        return (rows, skippedUnsupported, skippedMissingOffset, skippedUnresolvedBool, arrayValuesLeftOut);
    }

    /// <summary>"Generate Cheat Table from Selection" command. The
    /// DataGrid binds its SelectedItems via the panel code-behind; we
    /// take the snapshot as a parameter so the VM doesn't have to
    /// reach into Avalonia's SelectedItems collection (which has AOT-
    /// hostile dynamic typing). The panel converts SelectedItems
    /// to an IList&lt;ScoredPropertyRow&gt; before invoking.</summary>
    [RelayCommand]
    private void GenerateCheatTable(IList<ScoredPropertyRow>? selected)
    {
        if (selected is null || selected.Count == 0)
        {
            StatusText = "Select at least one row first (Ctrl/Shift+click adds more).";
            return;
        }

        var (rows, skippedUnsupported, skippedMissingOffset, skippedUnresolvedBool, arrayValuesLeftOut) =
            BuildRowsFromSelection(selected);

        if (rows.Count == 0)
        {
            StatusText = skippedUnsupported > 0
                ? $"Selected rows aren't freeze-supported " +
                  $"(struct / array / non-scalar types). 0 entries in batch."
                : skippedUnresolvedBool > 0
                    ? $"Selected bools could not be resolved on this engine ({skippedUnresolvedBool}) — " +
                      "freezing them whole would stamp neighbouring bools. 0 entries in batch."
                    : "Selection produced 0 valid rows — nothing to write.";
            return;
        }

        var now = DateTime.Now;
        string title = $"UE5CEDumper Interesting Properties — " +
                       $"{rows.Count} row{(rows.Count == 1 ? "" : "s")} " +
                       $"@ {now:yyyy-MM-dd HH:mm}";
        string ct = CheatTableBuilder.Build(title, rows);
        string defaultName = CheatTableBuilder.DefaultFileName(
            processName: "InterestingProperties", now);

        var skipped = skippedUnsupported + skippedMissingOffset;
        StatusText = $"Generated {rows.Count} entries"
            + (skipped > 0 ? $" (skipped {skipped} unsupported / malformed)" : "")
            + (skippedUnresolvedBool > 0
                ? $" (skipped {skippedUnresolvedBool} bool(s) whose bit could not be resolved)" : "")
            + (arrayValuesLeftOut > 0
                ? Res.Format("str.InterestingProps.ArrayValuesLeftOut", arrayValuesLeftOut, Constants.MaxArrayValueRows) : "")
            + ".";

        RequestSaveCheatTable?.Invoke(defaultName, ct);
    }
}
