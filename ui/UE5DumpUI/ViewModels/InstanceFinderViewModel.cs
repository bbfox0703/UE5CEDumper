using System.Collections.Generic;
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
/// ViewModel for the Instance Finder panel.
/// Search for instances by class name, view live values, export CE XML.
/// </summary>
public partial class InstanceFinderViewModel : ViewModelBase, IDisposable
{
    private readonly IDumpService _dump;
    private readonly ILoggingService _log;
    private readonly IPlatformService _platform;
    private bool _disposed;

    private EngineState? _engineState;

    /// <summary>[CEXPORT-ENUMNAMES-NOTE] A walk said UEnum::Names was never located (the DLL's process-wide latch).</summary>
    private bool _enumNamesFailed;

    // Monotonic guard for the field walk: a fast instance selection must not be
    // clobbered by a slower walk_instance for a previously-selected instance
    // (which would render A's fields under B and desync the CE XML export).
    private int _fieldLoadId;

    // Monotonic guard for the class search: a re-run triggered by a class-noise
    // toggle (or a fresh manual search) supersedes any in-flight search, so a
    // slow response can't clobber _allInstances after a newer one already landed.
    private int _searchGen;

    // True once a class/name search has run (so a class-noise toggle re-RUNS the
    // server scan with the new exclusion set). False on the reverse-address path,
    // where a toggle on leftover facets must NOT trigger a class search.
    private bool _hasActiveClassSearch;

    // The class/name query that produced the current results — replayed verbatim by
    // a class-noise re-run (the toggle changed the exclusion set, not the query, and
    // the user may have edited the boxes without pressing Search).
    private string _lastClassQuery = "";
    private string _lastNameQuery = "";

    // Cancels an in-flight class-noise re-run when another toggle lands fast
    // (debounce-by-cancel — discrete ticks, so no timer needed here).
    private CancellationTokenSource? _reRunCts;

    // Debounce timer for the temporary keyword filter box (200 ms; mirrors Object Tree).
    private System.Threading.Timer? _filterDebounce;

    // Address format
    [ObservableProperty] private int _selectedAddressFormatIndex;
    private AddressFormat AddrFormat => (AddressFormat)SelectedAddressFormatIndex;

    /// <summary>Whether CE XML export should collapse pointer/array nodes.</summary>
    public bool CollapsePointerNodes { get; set; }

    /// <summary>Max array element count for inline reading (2^N, default 128).</summary>
    private int _arrayLimit = Constants.DefaultArrayLimit;
    public int ArrayLimit
    {
        get => _arrayLimit;
        set
        {
            if (_arrayLimit == value) return;
            _arrayLimit = value;
            // Auto-refresh selected instance with new limit
            if (SelectedInstance != null)
                _ = LoadInstanceFieldsAsync(SelectedInstance);
        }
    }

    /// <summary>Max struct sub-fields to show in preview (0 = none, default 2, max 6).</summary>
    private int _previewLimit = Constants.DefaultPreviewLimit;
    public int PreviewLimit
    {
        get => _previewLimit;
        set
        {
            if (_previewLimit == value) return;
            _previewLimit = value;
            // Auto-refresh selected instance with new limit
            if (SelectedInstance != null)
                _ = LoadInstanceFieldsAsync(SelectedInstance);
        }
    }

    /// <summary>Max CE DropDownList entries (2^N, default 512), in the CE XML exports and on a +CE enum record.</summary>
    public int DropDownLimit { get; set; } = Constants.DefaultDropDownLimit;

    /// <summary>CE String leaf display length (2^N chars; 16..4096, default 256).
    /// Seeded from the toolbar master; passed to CE XML export.</summary>
    public int CeStringLength { get; set; } = Constants.DefaultCeStringLength;

    /// <summary>[CEXML-STRING-CAPACITY] 2026-11-19 Leave exported String records editable in CE (off by default: each
    /// carries a read-only drop-down list). Seeded from the toolbar master; passed to CE XML export.</summary>
    public bool CeEditableStrings { get; set; }

    /// <summary>[CEXML-FIND-ENTRY] 2026-12-18 Put a Find entry first in each exported array, map and set group (off by
    /// default). Seeded from the toolbar master; passed to CE XML export.</summary>
    public bool CeFindEntries { get; set; }

    /// <summary>[CEXML-FIND-ENTRY] A flat list with at most this many rows gets no Find entry. Seeded from the toolbar
    /// master; passed to CE XML export.</summary>
    public int CeFindSkipFlatUpTo { get; set; } = CeXmlExportService.CeFindSkipFlatUpToDefault;

    // --- Class name search ---
    [ObservableProperty] private string _searchClassName = "";
    /// <summary>Optional object-name filter (case-insensitive substring), ANDed
    /// with the class query. Resolved DLL-side (filter-then-cap) so it doesn't
    /// miss matches the way a client-side filter on capped class results would —
    /// but the returned list is still capped at <c>limit</c>; truncation is
    /// surfaced in the status text. Either box may be empty: class-only,
    /// name-only, or both.</summary>
    [ObservableProperty] private string _searchObjectName = "";
    [ObservableProperty] private bool _exactMatch;

    /// <summary>Opt-in: scan GObjects from the high (newest-allocated) end so the
    /// most-recently-spawned instances survive the result cap — use to catch a
    /// just-spawned enemy. Off (default) keeps the lowest indices (CDO /
    /// class-default / earliest instances — good for finding a Blueprint's
    /// template/defaults).</summary>
    [ObservableProperty] private bool _newestFirst;

    /// <summary>Configurable result cap (the server returns at most this many rows;
    /// the GObjects scan itself is always exhaustive). Raised from the old hard 500
    /// to 5000 so a wanted instance is far less likely to fall off the end, and
    /// server-side class-noise exclusion frees cap slots on top. Clamped 100..50000
    /// (UI NumericUpDown + a DLL-side clamp).</summary>
    [ObservableProperty] private int _instanceSearchCap = Constants.DefaultInstanceSearchCap;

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

    /// <inheritdoc cref="InstanceSearchCap"/>
    public decimal? InstanceSearchCapValue
    {
        get => (decimal)InstanceSearchCap;
        set
        {
            InstanceSearchCap = NumericInput.KeepCurrentIfEmpty(value, InstanceSearchCap);
            // [SNAPINTERVAL-2026-08-20] Notify UNCONDITIONALLY. A rejected or emptied entry
            // leaves the backing value unchanged, so nothing else would raise a change and the
            // control would keep painting an empty box while a different value was in force.
            OnPropertyChanged();
        }
    }

    partial void OnInstanceSearchCapChanged(int value) => OnPropertyChanged(nameof(InstanceSearchCapValue));


    /// <summary>Temporary client-side keyword filter over the CURRENTLY-RETURNED
    /// rows (whitespace-separated terms ANDed across Name / Class / Address, like
    /// the Object Tree box). Separate from the class-noise <see cref="ClassFilter"/>:
    /// this only narrows what's already on screen (cap-blind, instant), it does not
    /// re-query the server. Debounced 200 ms.</summary>
    [ObservableProperty] private string _instanceFilterText = "";

    [ObservableProperty] private ObservableCollection<InstanceResult> _instances = new();
    /// <summary>Keeps the instances grid's selection and scroll position across filter edits
    /// [KEYWORD-BOX-VIEW-KEEP]; the panel attaches it.
    /// Not keyed on the address: selecting a NEW row object walks it, so a row a server re-run
    /// replaced is left unselected rather than re-selected by the View.</summary>
    public FilterViewKeeper InstancesView { get; } = new();
    [ObservableProperty] private bool _isXrefBatchRunning;
    [ObservableProperty] private InstanceResult? _selectedInstance;
    [ObservableProperty] private ObservableCollection<LiveFieldValue> _fields = new();
    [ObservableProperty] private bool _isSearching;
    [ObservableProperty] private bool _isLoadingFields;
    [ObservableProperty] private bool _hasInstances;
    [ObservableProperty] private bool _hasFields;
    [ObservableProperty] private string _ceXmlOutput = "";
    [ObservableProperty] private bool _showCeXml;
    [ObservableProperty] private string _statusText = "";

    // --- Address-to-Instance reverse lookup ---
    [ObservableProperty] private string _lookupAddress = "";
    [ObservableProperty] private string _lookupStatusText = "";
    [ObservableProperty] private bool _isLookingUp;

    // Container-aware results: addresses that fall inside an ArrayProperty
    // heap buffer rather than within a UObject's PropertiesSize.
    [ObservableProperty] private ObservableCollection<ContainerMatch> _containerMatches = new();
    [ObservableProperty] private bool _hasContainerMatches;

    /// <summary>
    /// Event raised when user wants to navigate to an address in the Live Walker.
    /// </summary>
    public event Action<string>? NavigateToLiveWalker;

    /// <summary>
    /// Event raised when the user wants to locate a found instance within the
    /// GWorld object graph (forward path search). Payload = instance address.
    /// </summary>
    public event Action<string>? LocateInGWorld;

    /// <summary>Engine-rooted counterpart of <see cref="LocateInGWorld"/> (path search
    /// rooted at the live UGameEngine). Payload = instance address.</summary>
    public event Action<string>? LocateInGameEngine;

    /// <summary>
    /// Event raised to locate the OWNER of a container match within the GWorld
    /// graph (the looked-up address fell inside a container element). The whole
    /// <see cref="ContainerMatch"/> is passed so the walker can drill the full
    /// (possibly multi-level) container chain to land ON the value — including
    /// deeply-nested values found by the recursive deep scan.
    /// </summary>
    public event Action<ContainerMatch>? LocateContainerInGWorld;

    /// <summary>Engine-rooted counterpart of <see cref="LocateContainerInGWorld"/>
    /// (path search rooted at the live UGameEngine).</summary>
    public event Action<ContainerMatch>? LocateContainerInGameEngine;

    /// <summary>Event raised to show the selected instance's related objects
    /// (components, GAS ASC → AttributeSets, Controller↔Pawn) in the Related
    /// tab. Payload = instance address.</summary>
    public event Action<string>? NavigateToRelatedObjects;

    /// <summary>Per-container element probe cap for the recursive deep container
    /// scan (the find_by_address fallback that locates values in deeply-nested,
    /// separately-allocated containers). Set from the top Options flyout.</summary>
    [ObservableProperty] private int _deepScanElemCap = 256;

    /// <summary>The backing list <see cref="Instances"/> is projected from (the class-noise and keyword
    /// filters), kept so a filter can re-project without re-searching. A class search fills it with its
    /// capped result; a reverse-address lookup REPLACES it with its single result, so the keyword filter
    /// hides and restores that row like any other ([W4-LOOKUP-FILTER]). Whether a class search is active
    /// is <c>_hasActiveClassSearch</c>, not whether this list is empty.</summary>
    private List<InstanceResult> _allInstances = new();

    /// <summary>Client-side class-noise filter: hides ticked classes (UI widgets,
    /// sound, system components) from <see cref="Instances"/>. Ticking re-runs
    /// <see cref="ApplyInstanceFilter"/> over <see cref="_allInstances"/>.</summary>
    public ClassFacetFilter ClassFilter { get; }

    /// <summary>Live "N hidden by class filter" note (empty when nothing hidden).
    /// Recomputed on every search + every class-filter toggle so the user can tell
    /// an empty grid caused by a stale exclusion from a genuine miss.</summary>
    [ObservableProperty] private string _classFilterNote = "";

    /// <summary>Per-session remembered keywords (LRU) surfaced as the temporary
    /// keyword box's AutoCompleteBox suggestions — see <see cref="KeywordSearchMemory"/>.
    /// A keyword is remembered only once typing settles AND it yielded rows.</summary>
    private readonly KeywordSearchMemory _filterMemory;
    public ObservableCollection<string> InstanceFilterHistory => _filterMemory.History;

    /// <summary>[AOBMAKER-EVAL-2026-09-29] The shared AOBMaker availability the AA push and the HEX / +CE buttons
    /// read. Never null: without a bridge it simply stays unavailable.</summary>
    public Helpers.AobMakerStatus AobMaker { get; }

    public InstanceFinderViewModel(IDumpService dump, ILoggingService log, IPlatformService platform,
                                   Helpers.AobMakerStatus? aobMaker = null)
    {
        _dump = dump;
        _log = log;
        _platform = platform;
        AobMaker = aobMaker ?? new Helpers.AobMakerStatus(null);
        _filterMemory = new KeywordSearchMemory(() => (InstanceFilterText, Instances.Count > 0));
        ClassFilter = new ClassFacetFilter(OnClassFilterChanged)
        {
            AutoDetectProvider = async names =>
                (await _dump.DetectNoiseClassesAsync(names))
                    .Select(n => (n.ClassName, n.IsNoise, n.Reason)).ToList(),
        };
    }

    /// <summary>Drop the instance list + walked fields so a reconnect never shows
    /// instances (and addresses) from the previous game or offers a stale field walk.
    /// Bumps the search/field tickets so an in-flight response can't
    /// repaint after this. Client-side only. Null <see cref="SelectedInstance"/>
    /// FIRST — a non-null selection's changed-handler triggers a pipe field walk.</summary>
    public void ClearOnDisconnect()
    {
        _reRunCts?.Cancel();
        try { _xrefBatchCts?.Cancel(); } catch { /* already disposed */ }
        _xrefBatchCts = null;   // a batch still unwinding writes nothing over what this clears
        SupersedeClassSearch();
        _fieldLoadId++;
        _hasActiveClassSearch = false;
        _lastClassQuery = "";
        _lastNameQuery = "";
        SelectedInstance = null;   // detach before clearing (null branch is a no-op)
        Instances.Clear();
        _allInstances.Clear();
        ClassFilter.Reset();
        ClassFilterNote = "";
        ContainerMatches.Clear();
        Fields.Clear();
        HasFields = false;
        HasContainerMatches = false;
        StatusText = "";
        LookupStatusText = "";
        _enumNamesFailed = false;   // [CEXPORT-ENUMNAMES-NOTE] the DLL's latch is the previous process's
    }

    /// <summary>
    /// Supersede any in-flight class search WITHOUT being one.
    ///
    /// <para>
    /// The <see cref="_searchGen"/> contract is "whoever bumps the generation takes over
    /// <see cref="IsSearching"/>", because <see cref="RunSearchCoreAsync"/>'s finally
    /// clears the flag only for the latest op (<c>if (gen == _searchGen)</c> — "only the
    /// latest op owns the flag"). A caller that bumps it while owning no search of its
    /// own — the reverse-address lookup, which owns <see cref="IsLookingUp"/> instead,
    /// or <see cref="ClearOnDisconnect"/> — would otherwise make the superseded search
    /// skip its clear with nothing else left to run it, and the indeterminate ProgressBar
    /// bound in InstanceFinderPanel.axaml would spin for the rest of the session with
    /// nothing in flight. Clearing it HERE is what makes the bumper an owner.
    /// </para>
    /// <para>
    /// Clearing is correct rather than merely convenient: the superseded response is
    /// discarded on arrival by the same generation guard, so from the user's point of
    /// view that search no longer exists.
    /// </para>
    /// </summary>
    private void SupersedeClassSearch()
    {
        _searchGen++;
        IsSearching = false;
    }

    /// <summary>Class-noise picker changed. When a class search is active the
    /// exclusion is server-authoritative — re-RUN the scan with the new
    /// <see cref="ClassFacetFilter.ExcludedClasses"/> so an instance previously
    /// buried past the cap can surface (and an unticked class returns). We also
    /// re-project the current rows immediately for instant feedback while the
    /// re-run is in flight. With no active search (reverse-address path), it's a
    /// plain client re-projection.</summary>
    private void OnClassFilterChanged()
    {
        ApplyInstanceFilter();   // instant: hide/show within the already-returned rows
        if (!_hasActiveClassSearch) return;

        // Supersede any in-flight re-run, then replay the SAME query server-side
        // with the updated exclusion set.
        _reRunCts?.Cancel();
        _reRunCts = new CancellationTokenSource();
        var ct = _reRunCts.Token;
        _ = ReRunWithExclusionsAsync(ct);
    }

    private async Task ReRunWithExclusionsAsync(CancellationToken ct)
    {
        try
        {
            await RunSearchCoreAsync(_lastClassQuery, _lastNameQuery, ClassFilter.ExcludedClasses, ct);
        }
        catch (OperationCanceledException)
        {
            // A newer toggle (or a fresh search) superseded this re-run — drop it.
        }
    }

    /// <summary>Re-project <see cref="_allInstances"/> into the bound
    /// <see cref="Instances"/> collection, hiding classes the user ticked in the
    /// class-noise filter. Runs after a class search and on every filter toggle.
    /// Preserves the current selection (and its loaded field grid) when the
    /// selected instance survives the filter — so toggling a noise class doesn't
    /// wipe what the user is inspecting.
    /// <para>
    /// <see cref="UiCollection.Reset"/> calls its detach callback UNCONDITIONALLY, so
    /// a bare <c>SelectedInstance = null</c> would fire
    /// <see cref="OnSelectedInstanceChanged"/> and clear <see cref="Fields"/>, and the
    /// restore at the bottom would re-enter the same handler and issue a FRESH
    /// <c>walk_instance</c> for the address already loaded: every 200 ms keystroke
    /// pause would blank the field grid and refetch it, and one class-noise tick would
    /// cost TWO walks because this method runs immediately and again when the server
    /// re-run lands. <see cref="_suppressSelectionSideEffects"/> keeps the
    /// detach/restore pair pure bookkeeping.
    /// </para>
    /// <para><c>internal</c> so a test can drive it deterministically, bypassing the
    /// 200 ms debounce — the same seam <c>PropertySearchViewModel.ApplyResultFilter</c>
    /// uses.</para></summary>
    internal void ApplyInstanceFilter()
    {
        var prev = SelectedInstance;
        // Two client-side filters layered: the class-noise picker (server-authoritative
        // after a re-run; this leg is belt-and-suspenders + instant pre-re-run feedback)
        // AND the temporary keyword box (whitespace = AND across Name/Class/Address).
        var terms = ObjectTreeFilter.SplitTerms(InstanceFilterText);
        var kept = _allInstances
            .Where(i => !ClassFilter.IsExcluded(i.ClassName)
                        && (terms.Length == 0
                            || ObjectTreeFilter.MatchesAllTerms(terms, i.Name, i.ClassName, i.Address)))
            .ToList();

        // Decide BEFORE mutating: only a selection that survives may skip the
        // clear-and-reload. Reference identity, exactly as the old Instances.Contains
        // check used — _allInstances hands out the same InstanceResult objects.
        bool selectionSurvives = prev != null && kept.Contains(prev);
        _suppressSelectionSideEffects = selectionSurvives;
        try
        {
            // Unchanged rows are not rebuilt at all [KEYWORD-BOX-VIEW-KEEP].
            InstancesView.Update(Instances, kept, () => SelectedInstance = null, InstanceFilterText);
            HasInstances = Instances.Count > 0;
            // After a server-side exclude re-run the excluded rows are no longer in
            // _allInstances, so "hidden" counts keyword-filtered rows (plus, briefly, the
            // just-ticked class before the re-run lands). Either way it's "hidden from the
            // returned set" — keep the label generic so it never mis-attributes.
            int hidden = _allInstances.Count - Instances.Count;
            ClassFilterNote = hidden > 0 ? $"{hidden} hidden by filter" : "";
            // Restore the selection. With the guard set this is pure bookkeeping: the
            // already-loaded Fields were never cleared and no second walk is issued.
            if (selectionSurvives) SelectedInstance = prev;
        }
        finally
        {
            _suppressSelectionSideEffects = false;
        }
    }

    /// <summary>Debounce the temporary keyword box (200 ms) then re-project the
    /// returned rows — purely client-side, no server round-trip. Mirrors the Object
    /// Tree filter so typing doesn't re-filter on every keystroke.</summary>
    partial void OnInstanceFilterTextChanged(string value)
    {
        if (_disposed) return;
        _filterDebounce?.Dispose();
        _filterDebounce = new System.Threading.Timer(
            _ => Avalonia.Threading.Dispatcher.UIThread.Post(ApplyInstanceFilter),
            null, 200, Timeout.Infinite);
        // Remember the keyword once typing settles (probe reads Instances.Count after
        // the 200 ms re-project has landed). Longer debounce than the filter itself.
        _filterMemory.Schedule(value);
    }

    /// <summary>Dispose the keyword debounce timer and cancel any in-flight class
    /// re-run when the VM is torn down — the Timer/CTS lambdas otherwise root the VM
    /// and can fire after teardown (mirrors ObjectTreeViewModel.Dispose).</summary>
    public void Dispose()
    {
        if (_disposed) return;
        _disposed = true;

        _filterDebounce?.Dispose();
        _filterDebounce = null;

        _filterMemory.Dispose();

        try { _reRunCts?.Cancel(); } catch { /* already disposed */ }
        _reRunCts?.Dispose();
        _reRunCts = null;

        try { _xrefBatchCts?.Cancel(); } catch { /* already disposed */ }
        _xrefBatchCts?.Dispose();
        _xrefBatchCts = null;

        GC.SuppressFinalize(this);
    }

    public void SetEngineState(EngineState state)
    {
        _engineState = state;
    }

    /// <summary>Cross-tab handoff entry point (the per-row "inst" buttons on
    /// Property Search / Value Search / Interesting Funcs+Props / Classes /
    /// Related). Runs a class-name search and clears any stale Object-name
    /// filter so the handoff lists instances of the class itself, not ANDed
    /// with a leftover name the user typed earlier.</summary>
    public async Task SearchForClassAsync(string className)
    {
        SearchObjectName = "";
        SearchClassName = className;
        if (SearchCommand.CanExecute(null))
            await SearchCommand.ExecuteAsync(null);
    }

    /// <summary>Cross-tab handoff that pre-fills BOTH the class field AND the
    /// object-name filter, then runs the search (the Object Tree right-click
    /// "Find Instances (Type + Name)"). Unlike <see cref="SearchForClassAsync"/>
    /// this keeps the supplied object name rather than clearing it, so the result
    /// is narrowed to that specific named instance of the class.</summary>
    public async Task SearchForClassAndNameAsync(string className, string objectName)
    {
        SearchClassName = className;
        SearchObjectName = objectName ?? "";
        if (SearchCommand.CanExecute(null))
            await SearchCommand.ExecuteAsync(null);
    }

    [RelayCommand]
    private async Task SearchAsync()
    {
        var className = SearchClassName?.Trim() ?? "";
        var nameFilter = SearchObjectName?.Trim() ?? "";
        // Need at least one criterion — both empty is a no-op (mirrors the DLL guard).
        if (className.Length == 0 && nameFilter.Length == 0) return;

        // A fresh manual query: drop any server-side exclusions left from a PREVIOUS
        // search (exclusion persists server-side, so a class hidden for "Pawn"
        // would otherwise silently filter "Inventory" — possibly with no visible row
        // to untick). Reset() does NOT fire onChanged, so this won't re-run here.
        _reRunCts?.Cancel();          // supersede an in-flight class-noise re-run
        ClassFilter.Reset();
        _hasActiveClassSearch = true;
        _lastClassQuery = className;
        _lastNameQuery = nameFilter;

        await RunSearchCoreAsync(className, nameFilter, ClassFilter.ExcludedClasses);
    }

    /// <summary>Core class/name scan, shared by the manual search and the
    /// class-noise re-run. <paramref name="excludeClasses"/> is sent server-side so
    /// excluded classes never consume a result-cap slot; the response's full-pool
    /// histogram drives the picker. A monotonic <see cref="_searchGen"/> guard drops
    /// a stale response when a newer search/re-run has already landed.</summary>
    private async Task RunSearchCoreAsync(string className, string nameFilter,
        IReadOnlyList<string> excludeClasses, CancellationToken ct = default)
    {
        int gen = ++_searchGen;
        bool reRun = excludeClasses.Count > 0;
        try
        {
            ClearError();
            IsSearching = true;
            StatusText = reRun ? "Re-searching..." : "Searching...";
            ShowCeXml = false;

            // The cap note names the Max this search was sent with: the Max box can change while the search runs.
            int capSent = InstanceSearchCap;
            var result = await _dump.FindInstancesAsync(
                className, ExactMatch, limit: capSent, newestFirst: NewestFirst,
                nameFilter: nameFilter, excludeClasses: excludeClasses, ct: ct);
            if (gen != _searchGen) return;   // superseded by a newer search/re-run

            // Keep the full (post-exclude) result so the keyword box can re-project
            // without re-searching. The picker is driven by the SERVER histogram —
            // tallied over the full matched pool PRE-exclude — so an excluded class
            // (or one whose instances all sit past the cap) still appears and can be
            // unticked. RebuildFromCounts preserves the excluded set and does NOT
            // fire onChanged (no re-run loop). The histogram is over the full scan,
            // so its counts are exact unless the scan was cut short.
            _allInstances = new List<InstanceResult>(result.Instances);
            ClassFilter.RebuildFromCounts(
                result.ClassHistogram.Select(c => (c.ClassName, c.Count)),
                result.ClassDistinct, countsPartial: result.Aborted);
            ApplyInstanceFilter();

            int found = _allInstances.Count;
            // truncated now means "more NON-EXCLUDED matches exist past the cap" — so
            // point at the levers that recover them: exclude noise, raise Max, or narrow.
            //
            // ⚠ "raise Max" is CONDITIONAL. This panel owns the control, but at its ceiling there
            // is nothing left to raise and the advice would send the user to a control that cannot
            // go higher. The clause comes from PartialResultNotice.RaiseMaxClause, which holds that
            // rule for the panels with a Max control (RaiseMaxClauseTests lists them), rather than
            // being re-derived here. [CLASSCAP]
            var capNote = result.Truncated
                ? $" — ⚠ capped at {found} of max {capSent:N0}; exclude noise classes"
                  + PartialResultNotice.RaiseMaxClause(capSent, Constants.MaxSearchCap)
                  + ", or narrow"
                : "";
            if (result.Aborted) capNote += PartialResultNotice.Cancelled();
            if (result.Scanned > 0)
            {
                var pct = result.NonNull > 0 ? 100.0 * result.Named / result.NonNull : 0;
                StatusText = $"Found {found} instances (scanned {result.Scanned:N0}, non-null {result.NonNull:N0}, named {result.Named:N0} ({pct:F1}%)){capNote}";
            }
            else
            {
                StatusText = $"Found {found} instances{capNote}";
            }
            _log.Info($"FindInstances: class='{className}' name='{nameFilter}' exclude={excludeClasses.Count} -> {found} results (scanned={result.Scanned}, nonNull={result.NonNull}, named={result.Named}, distinct={result.ClassDistinct}, aborted={result.Aborted})");
        }
        catch (OperationCanceledException) when (ct.IsCancellationRequested)
        {
            // OUR re-run was superseded by a newer toggle / fresh search — let the
            // caller (ReRunWithExclusionsAsync) swallow it; not an error. The manual
            // path passes ct=default, so this filter never matches there.
            throw;
        }
        catch (Exception ex)
        {
            if (gen != _searchGen) return;   // stale failure — don't clobber newer state
            SetError(ex);
            StatusText = "Search failed";
            _log.Error($"FindInstances failed for class='{className}' name='{nameFilter}'", ex);
        }
        finally
        {
            if (gen == _searchGen) IsSearching = false;   // only the latest op owns the flag
        }
    }

    [RelayCommand]
    private async Task LookupAddressAsync()
    {
        if (string.IsNullOrWhiteSpace(LookupAddress)) return;

        // Reverse-address lookup is not a class set: supersede any in-flight class
        // search / class-noise re-run (cancel + bump the gen guard so a late response
        // can't overwrite the single lookup result) and stop class-noise toggles from
        // re-running a class search over the now-stale leftover facets. The bump also
        // has to release IsSearching, which this command does not otherwise own — see
        // SupersedeClassSearch.
        _reRunCts?.Cancel();
        SupersedeClassSearch();
        _hasActiveClassSearch = false;

        try
        {
            ClearError();
            IsLookingUp = true;
            LookupStatusText = "Looking up...";
            ShowCeXml = false;

            // Reject malformed input up-front. The DLL silently parses "0xajsd;jald"
            // to 0 (noexcept StrToAddr) and searches for a UObject at 0, so sending it
            // would surface a misleading "No UObject found at this address".
            if (!AddressHelper.TryNormalizeAddress(LookupAddress, _engineState?.ModuleBase, out var addrStr,
                    _engineState?.ModuleName, _engineState?.CeModuleName))
            {
                LookupStatusText = "Invalid address — expected hex (e.g. 0x7FF... or module.exe+RVA)";
                SelectedInstance = null;   // detach before clearing the bound collection
                Instances.Clear();
                _allInstances.Clear();
                ClassFilter.Reset();       // the lookup result isn't a class set
                ClassFilterNote = "";
                ContainerMatches.Clear();
                Fields.Clear();
                HasFields = false;
                HasContainerMatches = false;
                return;
            }

            // The deep-descent caveat names the element cap this lookup was sent with: the Options slider can change
            // the cap while the lookup runs.
            int elemCapSent = DeepScanElemCap;
            var result = await _dump.FindByAddressAsync(addrStr, elemCapSent);

            SelectedInstance = null;   // detach before clearing the bound collection
            Instances.Clear();
            _allInstances.Clear();
            ClassFilter.Reset();       // the lookup result isn't a class set
            ClassFilterNote = "";
            Fields.Clear();
            HasFields = false;
            ContainerMatches.Clear();

            // Container matches: address falls inside a UObject's TArray heap buffer.
            // The DLL always runs this scan when scan_containers=true, so we can
            // surface them even when the standard UObject containment check
            // already produced a match (the container path is more specific).
            foreach (var cm in result.ContainerMatches)
                ContainerMatches.Add(cm);
            HasContainerMatches = ContainerMatches.Count > 0;

            // Build a "[scanned X/Y in Zms]" suffix so the user can tell a
            // clean miss from a deadline-truncated scan — important when
            // testing on big games (FF7 Rebirth ~430K objects).
            //
            // That needs both passes' bounds: the DLL folds the deep pass into the
            // counters (its deadline flag included, so a partial-but-successful deep
            // pass does not read as complete), and `container_scan.deep_scan` is parsed
            // here so a deep MISS reveals that the per-container element cap — not
            // exhaustion — could have ended the search. PartialResultNotice.ScanSuffix
            // names both bounds.
            string scanSuffix = result.ContainerScan is { } cs
                ? PartialResultNotice.ScanSuffix(
                      cs.ObjectsScanned, cs.ObjectsTotal, cs.DurationMs,
                      cs.DeadlineHit, cs.DeepScan, elemCapSent,
                      anyContainerMatch: result.ContainerMatches.Count > 0)
                : "";

            if (result.Found)
            {
                var instance = new InstanceResult
                {
                    Address = result.Address,
                    Index = result.Index,
                    Name = result.Name,
                    ClassName = result.ClassName,
                    OuterAddr = result.OuterAddr,
                };
                // [W4-LOOKUP-FILTER] Into the BACKING list too. It was emptied just above, and every
                // later ApplyInstanceFilter re-projects from it -- without this a leftover keyword, or
                // clearing it, would erase the lookup result for good while the status line still
                // reported a match.
                // ⛔ The keyword is NOT cleared here: it is an [ObservableProperty], and the assignment
                // re-enters the filter (harmless, as the backing list holds the row, but still not the
                // lookup's call to make).
                _allInstances.Add(instance);
                Instances.Add(instance);
                HasInstances = true;

                // "nearest" means the address is BEYOND the UObject's
                // PropertiesSize — we are NOT inside it (typically raw heap /
                // native allocation, or a container buffer the value lives in).
                // Don't auto-walk it: presenting its fields implies the value
                // lives there, which is misleading. Surface it as a clickable
                // hint and warn instead. ("backward" is a real subobject the DLL
                // validated, so auto-walking it is genuinely useful — keep it.)
                bool lowConfidence = result.MatchKind == "nearest";
                if (!lowConfidence)
                    SelectedInstance = instance;  // Auto-select to trigger field loading

                // Be honest about confidence — "nearest" / "backward" mean addr
                // is BEYOND the UObject's PropertiesSize, often misleading
                // (especially for heap-allocated container data).
                var matchInfo = result.MatchKind switch
                {
                    "exact"    => "Exact UObject match",
                    "contains" => $"Inside {result.Name} (offset +0x{result.OffsetFromBase:X})",
                    "backward" => $"Past {result.Name} (offset +0x{result.OffsetFromBase:X}) — backward scan",
                    "nearest"  => $"⚠ Not inside any UObject — this value is likely raw heap / native data. Nearest is {result.Name} at +0x{result.OffsetFromBase:X} (click the row to inspect it anyway).",
                    _          => $"Match: {result.Name} (offset +0x{result.OffsetFromBase:X})",
                };
                if (HasContainerMatches)
                    matchInfo += $" — found in {ContainerMatches.Count} container(s) below";
                LookupStatusText = matchInfo + scanSuffix;
                _log.Info($"FindByAddress: '{addrStr}' -> {matchInfo}{scanSuffix}");
            }
            else if (HasContainerMatches)
            {
                HasInstances = false;
                LookupStatusText = $"Inside {ContainerMatches.Count} container(s) — see list below" + scanSuffix;
                _log.Info($"FindByAddress: '{addrStr}' -> {ContainerMatches.Count} container matches only{scanSuffix}");
            }
            else
            {
                HasInstances = false;
                LookupStatusText = "No UObject found at this address" + scanSuffix;
                _log.Info($"FindByAddress: '{addrStr}' -> not found{scanSuffix}");
            }
        }
        catch (Exception ex)
        {
            SetError(ex);
            LookupStatusText = "Lookup failed";
            _log.Error($"FindByAddress failed for '{LookupAddress}'", ex);
        }
        finally
        {
            IsLookingUp = false;
        }
    }

    [RelayCommand]
    private void OpenContainerOwner(ContainerMatch? match)
    {
        if (match == null || string.IsNullOrEmpty(match.OwnerAddress)) return;
        // Live Walker doesn't yet auto-drill into the array element; opening
        // the owner UObject lets the user click into the field manually.
        // Pass a hint string in status so they know what to look for.
        LookupStatusText = $"Opened {match.DisplayPath} — drill into '{match.FieldName}' in Live Walker";
        NavigateToLiveWalker?.Invoke(match.OwnerAddress);
    }

    /// <summary>Set while <see cref="ApplyInstanceFilter"/> detaches and re-attaches a
    /// selection that SURVIVES the filter. Both transitions are bookkeeping forced by
    /// <see cref="UiCollection.Reset"/>, not user intent, so neither may clear the
    /// loaded field grid nor issue a walk. Never set when the selection is genuinely
    /// going away — that case still clears normally.</summary>
    private bool _suppressSelectionSideEffects;

    partial void OnSelectedInstanceChanged(InstanceResult? value)
    {
        // A detach/re-attach around a collection rebuild: the instance is unchanged, so
        // its already-walked Fields stay valid and re-walking them would be a pipe
        // round-trip that produces the identical grid. Bailing on BOTH transitions is
        // what keeps _fieldLoadId untouched, so an in-flight walk for this same
        // instance still lands instead of being orphaned by the null hop.
        if (_suppressSelectionSideEffects) return;

        if (value != null)
        {
            _ = LoadInstanceFieldsAsync(value);
        }
        else
        {
            // Supersede any in-flight field walk AND clear the loading flag here:
            // the superseded walk bails in its finally without touching the flag
            // (id != _fieldLoadId), and no successor load runs to reset it.
            _fieldLoadId++;
            IsLoadingFields = false;
            Fields.Clear();
            HasFields = false;
            ShowDefinitionNotice(false);
        }
    }

    private string _statusBeforeDefinitionNotice = "";

    /// <summary>[CEXML-DEFINITION-VIEW-AS-DATA] The definition notice describes the rows shown, so it comes and goes
    /// with them, giving back the line it covered -- unless something has replaced it since.</summary>
    private void ShowDefinitionNotice(bool definitionRows)
    {
        bool shown = StatusText == LiveWalkerViewModel.DefinitionViewText;
        if (definitionRows && !shown)
        {
            _statusBeforeDefinitionNotice = StatusText;
            StatusText = LiveWalkerViewModel.DefinitionViewText;
        }
        else if (!definitionRows && shown)
        {
            StatusText = _statusBeforeDefinitionNotice;
        }
    }

    /// <summary>[R7-S14] Which instance, at which Array Limit, the rows in <see cref="Fields"/> were walked for. Set with
    /// the rows, never before: while a newer walk is in flight Fields still holds the previous one, and the export
    /// must know that instead of pairing those rows with the new selection or limit.</summary>
    private InstanceResult? _fieldsInstance;
    /// <summary>[CEXML-DEFINITION-VIEW-AS-DATA] The fields shown are a type's definition (its member layout), not an
    /// instance's data: nothing may be read, written or exported at their offsets.</summary>
    private bool _fieldsAreDefinition;
    private int _fieldsArrayLimit;

    private async Task LoadInstanceFieldsAsync(InstanceResult instance)
    {
        int id = ++_fieldLoadId;
        try
        {
            ClearError();
            IsLoadingFields = true;
            ShowCeXml = false;

            int limit = ArrayLimit;   // [R7-S14] the limit this walk is taken at
            var result = await _dump.WalkInstanceAsync(instance.Address, arrayLimit: limit, previewLimit: PreviewLimit);
            if (id != _fieldLoadId) return;   // a newer selection / limit change superseded us

            // Compute base address for FieldAddress calculation
            ulong baseAddr = 0;
            try
            {
                if (!string.IsNullOrEmpty(result.Address))
                    baseAddr = Convert.ToUInt64(result.Address.Replace("0x", "").Replace("0X", ""), 16);
            }
            catch { /* ignore parse failures */ }

            Fields.Clear();
            _fieldsAreDefinition = result.IsDefinition;
            _enumNamesFailed |= result.EnumNamesFailed;   // [CEXPORT-ENUMNAMES-NOTE] a process-wide latch
            foreach (var f in result.Fields)
            {
                // [CEXML-DEFINITION-VIEW-AS-DATA] A definition's offsets are a type's layout, not addresses in the type
                // object (a "ScriptStruct" / "Class" search lists types).
                if (baseAddr != 0 && !result.IsDefinition)
                    f.FieldAddress = $"0x{baseAddr + (ulong)f.Offset:X}";
                Fields.Add(f);
            }

            HasFields = Fields.Count > 0;
            ShowDefinitionNotice(result.IsDefinition);
            _fieldsInstance = instance;       // [R7-S14]
            _fieldsArrayLimit = limit;
        }
        catch (Exception ex)
        {
            if (id != _fieldLoadId) return;   // stale failure — don't clobber newer state
            SetError(ex);
            _log.Error($"Failed to walk instance at {instance.Address}", ex);
        }
        finally
        {
            if (id == _fieldLoadId)   // only the latest walk owns the loading flag
                IsLoadingFields = false;
        }
    }

    [RelayCommand]
    private async Task ExportCeXmlAsync()
    {
        if (SelectedInstance == null) return;
        if (_fieldsAreDefinition && ReferenceEquals(_fieldsInstance, SelectedInstance))
        {
            StatusText = LiveWalkerViewModel.DefinitionNoDataText(LiveWalkerViewModel.ExportCeLabel);
            return;
        }
        // [R7-S14] Fields holds the LAST walk that landed. While a newer one is in flight -- another instance picked, or
        // the Array Limit changed -- those rows belong to the previous selection or limit, and exporting them would
        // put A's layout under B's root, or resolve the structs at one limit and the top level at another.
        if (!ReferenceEquals(_fieldsInstance, SelectedInstance) || _fieldsArrayLimit != ArrayLimit)
        {
            // A walk that FAILED leaves the previous rows too, with its error shown: then re-selecting is what helps.
            StatusText = "The fields shown are not this selection's — copy again once they have loaded "
                         + "(if loading failed, re-select the instance).";
            return;
        }
        // [R7-S14] A walk started DURING the export owns the loading flag: do not clear it under that walk.
        int loadIdAtStart = _fieldLoadId;

        try
        {
            ClearError();
            IsLoadingFields = true;

            // [R7-S11] ONE snapshot of the walk and the limit, taken before the first await: the Array Limit setter
            // re-walks and clears Fields, so reading them again after an await could describe a different walk from
            // the one exported.
            var fields = new List<LiveFieldValue>(Fields);
            var exported = FixedArrays.Expand(fields);
            int arrayLimit = _fieldsArrayLimit;
            // [R7-S13] ...and the instance those fields belong to: the user can pick another one during the resolve,
            // and A's layout must not go out under B's root address and name.
            var inst = _fieldsInstance!;

            // Pre-resolve StructProperty inner fields via DLL
            StatusText = "Resolving struct fields...";
            // lean: this resolve feeds GenerateInstanceXml (a CE XML export), which
            // reads structure only — see the LEAN contract in Fern.cpp / §10.6.
            // [CEXPORT-ENUMNAMES-NOTE] The resolve's own walks may be the first to meet an enum, and so the latch.
            Dictionary<string, List<LiveFieldValue>> resolvedStructs;
            using (CeXmlExportService.WatchEnumNamesLatch(out var latchSeen))
            {
                resolvedStructs = await CeXmlExportService.ResolveStructFieldsAsync(
                    _dump, exported, arrayLimit: arrayLimit, lean: true);
                _enumNamesFailed |= latchSeen.Value;
            }

            // Compute root address in user-selected format
            var rootAddress = AddressHelper.FormatAddress(
                inst.Address, _engineState?.CeModuleName, _engineState?.ModuleBase, AddrFormat);

            StatusText = "Generating CE XML...";
            // [CEXPORT-ENUMNAMES-NOTE] Over every field the export emits, as ExportStatus is.
            var notes = new[]
            {
                _engineState?.StrideExportNote ?? "",   // [CEXPORT-STRIDE-NOTE]
                CeXmlExportService.EnumNamesNote(_enumNamesFailed,
                    exported.Concat(resolvedStructs.Values.SelectMany(v => v))),
            };
            var xml = CeXmlExportService.GenerateInstanceXml(
                rootAddress, inst.Name, inst.ClassName,
                exported, resolvedStructs,
                collapsePointerNodes: CollapsePointerNodes,
                maxDropDownEntries: DropDownLimit,
                ceStringLength: CeStringLength,
                ceEditableStrings: CeEditableStrings,
                ceFindEntries: CeFindEntries,
                ceFindSkipFlatUpTo: CeFindSkipFlatUpTo,
                headerNotes: notes);
            // [W5-INSTEXPORT-TRUNC] Read HERE, before the clipboard await: the flag is [ThreadStatic] ("read right after
            // the synchronous Generate* call"), and after an await this method may resume on another thread.
            bool truncated = CeXmlExportService.LastExportTruncated;

            if (!await Helpers.ClipboardDelivery.TryAsync(_platform, xml))
            {
                StatusText = "";
                SetError(Helpers.ClipboardDelivery.FailureText("the CE XML"));
                _log.Warn($"CE XML export produced {xml.Length} chars but the clipboard " +
                          $"refused the write for instance {inst.Name}");
                return;
            }
            // [W5-INSTEXPORT-TRUNC] The copy SUCCEEDED, so say whether it is complete -- in this panel's terms.
            // [INSTEXPORT-TRUNC-ADVICE] [R7-S6] ...naming a lever only when it changes the ENTRY COUNT, which is what
            // the size guard's measure mostly is [CEXML-CAP-60K]. Collapse Pointer Nodes (group folding) and the DropDown
            // Limit (dropdown attached or not) emit the same entries; the Array Limit shrinks the export only when a
            // walked container is bound by it. Otherwise no toolbar setting helps.
            // [R7-S11] ...over every field the export emitted: the top level AND the containers the resolved structs
            // carry, which are walked at the same Array Limit.
            StatusText = ExportStatus(truncated, fields.Concat(resolvedStructs.Values.SelectMany(v => v)).ToList(),
                                      arrayLimit)
                       + CeXmlExportService.EnumNamesStatus(notes);
            _log.Info($"CE XML copied to clipboard for instance {inst.Name} ({resolvedStructs.Count} structs resolved)"
                      + (truncated ? " — TRUNCATED at the size guard" : ""));
        }
        catch (Exception ex)
        {
            StatusText = "";
            SetError(ex);
            _log.Error("Failed to export CE XML", ex);
        }
        finally
        {
            if (_fieldLoadId == loadIdAtStart) IsLoadingFields = false;   // [R7-S14]
        }
    }

    /// <summary>[INSTEXPORT-TRUNC-ADVICE] The status after a SUCCESSFUL copy. Truncated: the Array Limit is named when
    /// any walked container holds more elements than the slider's minimum -- lowering it shrinks every container longer
    /// than the new limit, not only one bound by the current limit [R7-X8] -- listing the largest first, with what
    /// lowering it costs; with no such container (scalars only), no toolbar lever, and the way to export a part instead. Complete: empty, unless a
    /// container came back clipped -- disclosed, naming no lever, because an array is also bound by the DLL's
    /// per-fetch cap, which no slider raises.</summary>
    internal static string ExportStatus(bool truncated, IReadOnlyList<LiveFieldValue> fields, int arrayLimit)
    {
        var bound = new List<(string Name, int Loaded, int Total)>();
        // [R7-X8] Every walked container, for the truncation advice: lowering the slider shrinks EVERY container longer
        // than the new limit, not only one bound by the current limit.
        var containers = new List<(string Name, int Loaded)>();
        foreach (var f in FixedArrays.WithElements(fields))
        {
            if (IsOneEntry(f)) continue;
            if (f.FixedArrayCut is { } cut) Add(cut.Name, cut.Loaded, cut.Total);
            else if (f.FixedElements?.FirstOrDefault() is { FixedArrayCut: null }) Add(f.Name, f.FixedCount, f.FixedCount);
            Add(f.Name, f.ArrayElements?.Count ?? 0, f.ArrayCount);
            Add(f.Name, f.MapElements?.Count ?? 0, f.MapCount);
            Add(f.Name, f.SetElements?.Count ?? 0, f.SetCount);
        }

        static string Names(IEnumerable<string> names)
        {
            var list = names.Distinct().ToList();
            return list.Count <= 3 ? string.Join(", ", list) : string.Join(", ", list.Take(3)) + $" +{list.Count - 3} more";
        }

        if (truncated)
        {
            string head = $"⚠ Copied, but TRUNCATED at the export's {CeXmlExportService.MaxEmitChars / (1024 * 1024):N0} M-character size guard — "
                        + "the CE table is incomplete";
            var levers = containers.Where(c => c.Loaded > Constants.MinArrayLimit)
                                   .OrderByDescending(c => c.Loaded)   // the ones that pay most, first
                                   .Select(c => c.Name).ToList();
            // Shrinking is not the same as fitting: beside a truncation driven by scalars a small container sheds a
            // few entries and the copy stays incomplete, so the part-export advice that always works stays too.
            return levers.Count > 0
                ? head + $"; lower the Array Limit to shrink it ({Names(levers)} then export only "
                       + "their first elements), or use Open in Live Walker → Copy CE Field for the part you need"
                : head + ", and no toolbar setting shrinks this export; use Open in Live Walker → Copy CE Field for "
                       + "the part you need";
        }

        var clipped = bound.Where(b => ContainerTruncation.IsTruncated(b.Loaded, b.Total)).ToList();
        if (clipped.Count == 0) return "";
        var shown = clipped.Take(3).Select(c => $"{c.Name} ({c.Loaded:N0} of {c.Total:N0})");
        return "Copied; only part of these containers was exported: " + string.Join(", ", shown)
               + (clipped.Count > 3 ? $" +{clipped.Count - 3} more" : "");

        // [R7-X8] Written as ONE entry at any length, so the Array Limit shrinks neither: a sparse delegate (EmitFields
        // sends only ArrayProperty / MulticastInline / Multicast to the array emitter) and a TArray<TFieldPath> (no CE
        // type for its element: one placeholder). Neither is a lever, nor a clipped export to disclose.
        static bool IsOneEntry(LiveFieldValue f) =>
            f.TypeName == "MulticastSparseDelegateProperty"
            || (f.TypeName == "ArrayProperty" && f.ArrayInnerType == "FieldPathProperty");

        void Add(string name, int loaded, int total)
        {
            if (loaded > 0) containers.Add((name, loaded));
            if (loaded > 0 && (loaded < total || loaded >= arrayLimit)) bound.Add((name, loaded, total));
        }
    }

    [RelayCommand]
    private async Task CopyFieldAddressAsync(LiveFieldValue? field)
    {
        // The rows shown decide, not the selection: a newer selection's walk may still be in flight ([R7-S14]).
        if (field == null || RefuseOnDefinitionRows(AddrLabel)) return;
        var hexAddr = FieldAddressOf(field);
        if (hexAddr.Length == 0) return;

        try
        {
            var formatted = AddressHelper.FormatAddress(
                hexAddr, _engineState?.CeModuleName, _engineState?.ModuleBase, AddrFormat);
            await _platform.CopyToClipboardAsync(formatted);
        }
        catch (Exception ex)
        {
            _log.Error($"Failed to copy address for {field.Name}", ex);
        }
    }

    [RelayCommand]
    private async Task CopyInstanceAddressAsync(InstanceResult? instance)
    {
        if (instance == null || string.IsNullOrEmpty(instance.Address)) return;

        try
        {
            var formatted = AddressHelper.FormatAddress(
                instance.Address, _engineState?.CeModuleName, _engineState?.ModuleBase, AddrFormat);
            await _platform.CopyToClipboardAsync(formatted);
        }
        catch (Exception ex)
        {
            _log.Error($"Failed to copy instance address for {instance.Name}", ex);
        }
    }

    /// <summary>Copy an instance's object name to the clipboard (mirrors Live
    /// Walker's per-object Name copy).</summary>
    [RelayCommand]
    private async Task CopyInstanceNameAsync(InstanceResult? instance)
    {
        if (instance == null || string.IsNullOrEmpty(instance.Name)) return;
        try { await _platform.CopyToClipboardAsync(instance.Name); }
        catch (Exception ex) { _log.Error("Failed to copy instance name", ex); }
    }

    /// <summary>Copy an instance's class name to the clipboard (mirrors Live
    /// Walker's per-object Class copy).</summary>
    [RelayCommand]
    private async Task CopyInstanceClassNameAsync(InstanceResult? instance)
    {
        if (instance == null || string.IsNullOrEmpty(instance.ClassName)) return;
        try { await _platform.CopyToClipboardAsync(instance.ClassName); }
        catch (Exception ex) { _log.Error("Failed to copy instance class name", ex); }
    }

    /// <summary>"Find Func": which UFunctions take this instance's class as a
    /// parameter/return value (find_functions_by_class — reflection, so native
    /// functions are included too, unlike the per-field bytecode xref). Opens
    /// the shared xref dialog in class mode.</summary>
    [RelayCommand]
    private async Task FindFunctionsForInstanceAsync(InstanceResult? instance)
    {
        if (instance == null || string.IsNullOrEmpty(instance.ClassAddress)) return;
        await Views.PropertyXrefDialog.ShowForClassAsync(
            instance.ClassName, instance.ClassAddress, _dump, _platform);
    }

    // Batch Find Func over the currently-filtered instance rows (or selected).
    // Many rows share a class, so dedup by ClassAddress within the run — each
    // distinct class is a full game-wide sweep done once. Skip already-scanned
    // (XrefInfo persists across the keyword filter).
    private CancellationTokenSource? _xrefBatchCts;

    [RelayCommand]
    private async Task BatchFindFuncsAsync(IList<InstanceResult>? selected)
    {
        var targets = ((selected != null && selected.Count > 0) ? selected : (IList<InstanceResult>)Instances).ToList();
        if (targets.Count == 0) { StatusText = "No instances to scan."; return; }

        // Cost is driven by DISTINCT not-yet-done classes, not raw row count.
        int distinctClasses = targets
            .Where(i => !string.IsNullOrEmpty(i.ClassAddress) && string.IsNullOrEmpty(i.XrefInfo))
            .Select(i => i.ClassAddress).Distinct().Count();
        if (distinctClasses > Constants.XrefBatchWarnThreshold)
        {
            var ok = await Views.ConfirmDialog.ShowAsync(
                "Batch: find functions",
                $"Scan {distinctClasses} distinct classes (across {targets.Count} rows)? Each class "
              + "runs a FULL game-wide reflection sweep; rows sharing a class reuse one scan. "
              + "Tip: narrow the filter first.",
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
        var classCache = new Dictionary<string, string>();
        int rows = 0, classesScanned = 0, reused = 0, partial = 0, cappedClasses = 0, xrefCap = 0;
        try
        {
            foreach (var inst in targets)
            {
                ct.ThrowIfCancellationRequested();
                rows++;
                // A partial cell is not a finished answer — re-running it can still find
                // more, so it must not be treated as cached.
                if (!string.IsNullOrEmpty(inst.XrefInfo) && !XrefFormat.IsPartialCell(inst.XrefInfo))
                { reused++; continue; }
                if (string.IsNullOrEmpty(inst.ClassAddress)) { inst.XrefInfo = "—"; continue; }
                if (classCache.TryGetValue(inst.ClassAddress, out var hit)) { inst.XrefInfo = hit; reused++; continue; }
                try
                {
                    var res = await _dump.FindFunctionsByClassAsync(inst.ClassAddress, true, 200, ct);
                    bool deadline = res.Scan?.DeadlineHit ?? false;
                    bool capped = res.Scan?.CapHit ?? false;           // [W3-XREF-CAP] its own cause
                    var summary = XrefFormat.FunctionsSummary(res.Xrefs, deadline, capped);
                    classCache[inst.ClassAddress] = summary;
                    inst.XrefInfo = summary;
                    classesScanned++;
                    if (deadline) partial++;
                    if (capped) { cappedClasses++; xrefCap = res.Scan!.Cap; }
                }
                catch (OperationCanceledException) { throw; }
                catch (Exception ex)
                {
                    inst.XrefInfo = "—";
                    _log.Error($"Batch Find Func failed for {inst.ClassName}", ex);
                }
                if ((rows & 0x7) == 0 && OnPanel())
                    StatusText = $"Find Func: {classesScanned} classes scanned ({rows}/{targets.Count} rows)…";
            }
            if (OnPanel()) StatusText = $"Find Func done: {classesScanned} classes scanned across {targets.Count} rows"
                       + (reused > 0 ? $" ({reused} reused/cached)." : ".")
                       // Counted per CLASS, not per row: one scan serves every row sharing
                       // a ClassAddress, so a partial verdict stamps all of them.
                       + PartialResultNotice.BatchPartialClause(partial, classesScanned, "class", units: "classes")
                       + PartialResultNotice.BatchCapClause(cappedClasses, classesScanned, xrefCap, "class", units: "classes");
        }
        catch (OperationCanceledException) when (ct.IsCancellationRequested)
        {
            if (OnPanel()) StatusText = $"Find Func cancelled ({classesScanned} classes scanned).";
        }
        catch (Exception ex)   // incl. a bare disconnect-OCE (token NOT cancelled)
        {
            _log.Error("Batch Find Func failed", ex);
            if (OnPanel()) StatusText = $"Find Func failed ({classesScanned} classes scanned).";
        }
        finally { IsXrefBatchRunning = false; }
    }

    /// <summary>Cancel an in-flight batch Find Func run.</summary>
    [RelayCommand]
    private void CancelXrefBatch() => _xrefBatchCts?.Cancel();

    /// <summary>Copy a container-match row's owning UObject address to the
    /// clipboard (mirrors the per-instance copy + Value Search's Copy Address).</summary>
    [RelayCommand]
    private async Task CopyContainerAddressAsync(ContainerMatch? match)
    {
        if (match == null || string.IsNullOrEmpty(match.OwnerAddress)) return;

        try
        {
            var formatted = AddressHelper.FormatAddress(
                match.OwnerAddress, _engineState?.CeModuleName, _engineState?.ModuleBase, AddrFormat);
            bool copied = await _platform.CopyToClipboardAsync(formatted);
            LookupStatusText = copied ? $"Copied {formatted}  ({match.OwnerClassName})"
                                      : Helpers.ClipboardConvenience.NotCopiedText(formatted);
        }
        catch (Exception ex)
        {
            _log.Error($"Failed to copy container owner address for {match.OwnerClassName}", ex);
        }
    }

    // --- [AOBM-INSTFINDER-CE] AOBMaker row actions ---

    /// <summary>[CEXML-DEFINITION-VIEW-AS-DATA] For a command on a row: refuse when the rows shown are a type's
    /// definition, whose owner + offset would land on a field of the type object itself.</summary>
    internal const string KeyAddrLabel = "str.InstanceFinder.Addr";   // the row's Addr button
    internal static string AddrLabel => Helpers.AobMakerStatus.Say(KeyAddrLabel, "Addr");

    private bool RefuseOnDefinitionRows(string action)
    {
        if (!_fieldsAreDefinition) return false;
        StatusText = LiveWalkerViewModel.DefinitionNoDataText(action);
        return true;
    }

    /// <summary>
    /// The address a CE-facing action should use for a walked field: its payload, which on a checked build sits past
    /// a delegate's access detector (<see cref="LiveFieldValue.PayloadAddress"/>). The fields can outlive a newer
    /// selection ([R7-S14]), so a field with no address of its own is placed on the instance it was walked from, not
    /// on the one selected now.
    /// </summary>
    private string FieldCeAddress(LiveFieldValue field)
        => string.IsNullOrEmpty(field.FieldAddress) ? FieldAddressOf(field) : field.PayloadAddress;

    /// <summary>A walked field's own address: its stamped one, else the offset on the instance it was walked from.</summary>
    private string FieldAddressOf(LiveFieldValue field)
    {
        if (!string.IsNullOrEmpty(field.FieldAddress)) return field.FieldAddress;
        var owner = _fieldsInstance?.Address;
        if (string.IsNullOrEmpty(owner)) return "";
        return ulong.TryParse(AobMakerActions.StripHexPrefix(owner), System.Globalization.NumberStyles.HexNumber,
                              System.Globalization.CultureInfo.InvariantCulture, out var baseAddr)
            ? $"0x{baseAddr + (ulong)field.Offset:X}"
            : "";
    }

    [RelayCommand]
    private async Task HexFieldAddressAsync(LiveFieldValue? field)
    {
        if (field == null || RefuseOnDefinitionRows(LiveWalkerViewModel.HexLabel)) return;
        var addr = FieldCeAddress(field);
        if (addr.Length == 0) return;
        StatusText = await AobMakerActions.HexAsync(AobMaker, addr, field.Name, _log);
    }

    [RelayCommand]
    private async Task AddFieldToCeAsync(LiveFieldValue? field)
    {
        if (field == null || RefuseOnDefinitionRows(LiveWalkerViewModel.AddToCeLabel)) return;
        var addr = FieldCeAddress(field);
        if (addr.Length == 0) return;
        StatusText = await AobMakerActions.AddRecordAsync(AobMaker, field.Name, addr,
            CeXmlExportService.MapFieldToCeRecordType(field, DropDownLimit), _log,
            _engineState?.ProcessId ?? 0, _engineState?.ModuleName ?? "", CeStringLength);
    }

    /// <summary>HEX only: a +CE record of an object's base would show its vtable pointer, which is rarely what
    /// the user wanted to watch.</summary>
    [RelayCommand]
    private async Task HexInstanceAddressAsync(InstanceResult? instance)
    {
        if (instance == null || string.IsNullOrEmpty(instance.Address)) return;
        StatusText = await AobMakerActions.HexAsync(AobMaker, instance.Address, instance.Name, _log);
    }

    [RelayCommand]
    private async Task HexContainerAddressAsync(ContainerMatch? match)
    {
        if (match == null || string.IsNullOrEmpty(match.OwnerAddress)) return;
        LookupStatusText = await AobMakerActions.HexAsync(AobMaker, match.OwnerAddress, match.OwnerClassName, _log);
    }

    [RelayCommand]
    private async Task GenerateCeAAScriptAsync(InstanceResult? instance)
    {
        if (instance == null || string.IsNullOrEmpty(instance.Address)) return;

        try
        {
            var symbolName = instance.ClassName.Replace(" ", "_").Replace("-", "_");

            var formattedAddr = AddressHelper.FormatAddress(
                instance.Address, _engineState?.CeModuleName, _engineState?.ModuleBase, AddrFormat);

            var xml = CeXmlExportService.GenerateRegisterSymbolXml(symbolName, formattedAddr);

            // [AOBM-INSTFINDER-AA] Push when the plugin is reachable, as Live Walker's AA button does; the clipboard
            // stays the fallback. The description is quoted the way Live Walker's is.
            var (text, isError) = await Helpers.AobMakerActions.PushAaScriptOrCopyAsync(
                AobMaker, _platform, "\"" + symbolName + "\"", xml, _log);
            if (isError)
            {
                SetError(text);
                _log.Warn($"CE AA script for {instance.ClassName} was generated but neither Cheat Engine nor the " +
                          "clipboard took it");
                return;
            }
            StatusText = text;
            _log.Info($"CE AA script delivered for {instance.ClassName}: {text}");
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error("Failed to generate CE AA script", ex);
        }
    }

    [RelayCommand]
    private void OpenInLiveWalker()
    {
        if (SelectedInstance == null) return;
        NavigateToLiveWalker?.Invoke(SelectedInstance.Address);
    }

    [RelayCommand]
    private void LocateSelectedInGWorld()
    {
        if (SelectedInstance == null) return;
        LocateInGWorld?.Invoke(SelectedInstance.Address);
    }

    // Engine-rooted counterpart — not gated on IsGWorldAvailable (engine
    // availability is independent of GWorld; the DLL reports no_engine via the
    // Live Walker banner).
    [RelayCommand]
    private void LocateSelectedInGameEngine()
    {
        if (SelectedInstance == null) return;
        LocateInGameEngine?.Invoke(SelectedInstance.Address);
    }

    [RelayCommand]
    private void ShowRelatedObjects()
    {
        if (SelectedInstance == null) return;
        NavigateToRelatedObjects?.Invoke(SelectedInstance.Address);
    }

    /// <summary>Locate a container match's OWNER within the GWorld graph — the
    /// looked-up address is a value inside a container element, so reach the
    /// owning object (via the shortest GWorld path) and auto-drill into the
    /// element so the user lands next to the value.</summary>
    [RelayCommand]
    private void LocateContainerOwnerInGWorld(ContainerMatch? match)
    {
        if (match == null || string.IsNullOrEmpty(match.OwnerAddress)) return;
        // Hand off the whole match — the Live Walker reaches the owner via the
        // GWorld path and drills the full container chain (outermost → element →
        // … → deepest value), which covers both 1-level struct-element values
        // and deeply-nested values from the recursive deep scan.
        LocateContainerInGWorld?.Invoke(match);
    }

    // Engine-rooted counterpart — not gated on IsGWorldAvailable (see above).
    [RelayCommand]
    private void LocateContainerOwnerInGameEngine(ContainerMatch? match)
    {
        if (match == null || string.IsNullOrEmpty(match.OwnerAddress)) return;
        LocateContainerInGameEngine?.Invoke(match);
    }
}
