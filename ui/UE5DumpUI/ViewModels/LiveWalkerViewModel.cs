using System;
using System.Collections.ObjectModel;
using System.Collections.Specialized;
using System.Diagnostics;
using System.Linq;
using System.Threading;
using Avalonia.Threading;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using UE5DumpUI.Core;
using UE5DumpUI.Helpers;
using UE5DumpUI.Models;
using UE5DumpUI.Services;

namespace UE5DumpUI.ViewModels;

/// <summary>
/// ViewModel for the Live Data Walker panel.
/// Browse GWorld hierarchy and navigate into any UObject by clicking pointers.
/// </summary>
public partial class LiveWalkerViewModel : ViewModelBase, IDisposable
{
    private readonly IDumpService _dump;
    private readonly ILoggingService _log;
    private readonly IPlatformService _platform;
    private readonly IAobMakerBridge? _aobMaker;
    private bool _disposed;

    // Cached GWorld walk result for back-navigation
    private WorldWalkResult? _cachedWorld;

    // Engine state for CE address formatting
    private EngineState? _engineState;

    /// <summary>[CEXPORT-ENUMNAMES-NOTE] A walk said UEnum::Names was never located. The DLL's latch is process-wide, so
    /// one walk saying it holds until the next session.</summary>
    private bool _enumNamesFailed;

    /// <summary>[CEXPORT-STRIDE-NOTE] The comment line a CSX opens with: a Structure Dissect has no dropdowns, so it has
    /// nothing to say about enum names.</summary>
    private IReadOnlyList<string> CsxNotes => new[] { _engineState?.StrideExportNote ?? "" };

    /// <summary>[CEXPORT-STRIDE-NOTE] The comment lines a CE table of <paramref name="exported"/> opens with.</summary>
    private IReadOnlyList<string> ExportNotes(IEnumerable<LiveFieldValue> exported) => new[]
    {
        _engineState?.StrideExportNote ?? "",
        CeXmlExportService.EnumNamesNote(_enumNamesFailed, exported),   // [CEXPORT-ENUMNAMES-NOTE]
    };

    // Cancels an in-flight Copy CE XML / Copy CE Field export (the ResolveDrilldown
    // pipe-walk phase, which can be long for deep/wide object graphs). Recreated per
    // export; the Cancel button binds to CancelExportCommand.
    private CancellationTokenSource? _exportCts;

    // [LW-DISCONNECT-STALE-STATUS] The export a disconnect cancelled. ClearOnDisconnect cancels through the
    // export's own token, so without this its handler cannot tell a dropped game from the Cancel button.
    private CancellationTokenSource? _exportCancelledByDisconnect;

    // Navigation breadcrumb stack
    [ObservableProperty] private ObservableCollection<BreadcrumbItem> _breadcrumbs = new();

    // ── Browser-style forward history ───────────────────────────────────────
    // Breadcrumbs is a PATH, not a history: Back and a breadcrumb jump TRUNCATE
    // it, and the removed crumbs land here (newest on top) so there is something to
    // go forward to, until the next fresh navigation invalidates them, exactly like
    // a browser drops its forward history when you follow a new link.
    //
    // Everything needed to re-render a level already lives on its BreadcrumbItem
    // (that is how Back re-renders `prev`), so replaying one is just pushing the
    // crumb back and rendering it — no extra state is captured here.
    private readonly Stack<ForwardStep> _forwardStack = new();

    /// <summary>
    /// One step <c>GoForwardAsync</c> can replay. Exactly one field is non-null,
    /// because the walker has TWO kinds of backwards navigation and a bare crumb
    /// can only express one of them:
    ///
    /// <list type="bullet">
    /// <item><b>Crumb</b> — a level Back / a breadcrumb jump TRUNCATED off the spine.
    /// The levels below it are still on screen, so Forward re-APPENDS this one.</item>
    /// <item><b>Spine</b> — a whole spine that a re-rooting navigation REPLACED
    /// (stepping back out of a bookmark restore, or out of an address re-root).
    /// Its crumbs do not attach to what is on screen now, so Forward swaps the
    /// whole list back in.</item>
    /// </list>
    ///
    /// A single stack holds both so one Forward press always means "undo the last
    /// Back", whichever kind it was — which is the only way the two can interleave
    /// correctly (walk out of a bookmark spine with N Backs, step out of the spine,
    /// then Forward N+1 times and arrive exactly where you started).
    /// </summary>
    private readonly record struct ForwardStep(BreadcrumbItem? Crumb, SpineSnapshot? Spine);

    /// <summary>
    /// A whole breadcrumb spine plus the world cache it was rendered against, kept
    /// so a navigation that REPLACED the spine can be undone. The crumb list is a
    /// shallow copy — the same <see cref="BreadcrumbItem"/> objects stay live, which
    /// is what carries each level's captured view state (selection + scroll anchor)
    /// through the round trip.
    /// </summary>
    private sealed record SpineSnapshot(List<BreadcrumbItem> Crumbs, WorldWalkResult? CachedWorld);

    /// <summary>Set while Back / Forward swaps the spine, so the CollectionChanged
    /// invalidation hook doesn't mistake that Clear+Add (or a Forward's re-push) for
    /// a fresh navigation and wipe the very history we're walking.</summary>
    private bool _replayingHistory;

    /// <summary>Drives the Forward button's IsEnabled. Kept as state rather than a
    /// computed property because <see cref="_forwardStack"/> isn't observable.</summary>
    [ObservableProperty] private bool _canGoForward;
    [ObservableProperty] private ObservableCollection<LiveFieldValue> _fields = new();
    [ObservableProperty] private bool _isLoading;

    /// <summary>True while a Copy CE XML / Copy CE Field export is resolving its object
    /// graph — drives the Cancel button's visibility. Distinct from <see cref="IsLoading"/>,
    /// which many navigation flows also raise, so the Cancel button appears only for the
    /// abortable export walk (not for every load).</summary>
    [ObservableProperty] private bool _isExporting;
    [ObservableProperty] private string _statusText = "";
    [ObservableProperty] private string _currentObjectName = "";
    [ObservableProperty] private string _currentClassName = "";
    [ObservableProperty] private string _currentAddress = "";
    [NotifyPropertyChangedFor(nameof(ShowEmptyStateLogo))]
    [ObservableProperty] private bool _hasData;
    [ObservableProperty] private LiveFieldValue? _selectedField;

    /// <summary>Prominent failure message shown as a centered warning banner in the
    /// empty grid area — used for "Locate in GWorld" failures (not_reachable,
    /// deadline, …) and locate exceptions. Empty = no banner. It takes the place of the
    /// idle-logo empty state so a failed locate doesn't look identical to "nothing loaded
    /// yet", and the actionable reason (<see cref="GWorldPathFailureStatus"/>) is not
    /// buried in the low-contrast top status line.</summary>
    [NotifyPropertyChangedFor(nameof(HasLocateFailure))]
    [NotifyPropertyChangedFor(nameof(ShowEmptyStateLogo))]
    [ObservableProperty] private string _locateFailureMessage = "";

    /// <summary>The failure banner's title — auto-switches between "Locate in GWorld
    /// failed" and "Locate in GameEngine failed" so the heading matches the root the
    /// user picked (the body already names the root; this keeps them consistent). Set
    /// by each locate method from its rootLabel; only shown while a banner is up.</summary>
    [ObservableProperty] private string _locateFailureTitle = "Locate failed";

    /// <summary>True when a <see cref="LocateFailureMessage"/> is present — drives the
    /// failure banner's visibility.</summary>
    public bool HasLocateFailure => !string.IsNullOrEmpty(LocateFailureMessage);

    /// <summary>Show the idle app-logo empty state ONLY when there is no data AND no
    /// locate failure to report — so the failure banner takes over the empty area
    /// instead of the logo.</summary>
    public bool ShowEmptyStateLogo => !HasData && string.IsNullOrEmpty(LocateFailureMessage);

    /// <summary>Whenever real data is shown (HasData goes true) the failure banner is
    /// retired structurally — independent of which path displayed the data (some nav
    /// paths set HasData directly and bypass UpdateDisplay). The banner is only ever
    /// raised while HasData is false, so this never clobbers a still-relevant banner.</summary>
    partial void OnHasDataChanged(bool value)
    {
        if (value) LocateFailureMessage = "";
        OnPropertyChanged(nameof(ShowBookmarkBar));

        // Data is showing again — the point at which a suspended auto-refresh can
        // meaningfully come back. Hooked HERE rather than in UpdateDisplay for the exact
        // reason this method's own comment gives above: "Start from GWorld" and the four
        // container views set HasData directly and never reach UpdateDisplay, and the
        // GWorld root is the first thing most reconnects do.
        if (value) ResumeAutoRefreshIfPending();
    }

    /// <summary>
    /// The other half of the resume trigger. Paired with <see cref="OnHasDataChanged"/>
    /// so the re-arm is ORDER-INDEPENDENT: the population paths set these two in
    /// different orders and <see cref="AutoRefreshCadence.ShouldResume"/> needs both, so
    /// whichever lands second is the one that fires. Neither alone is sufficient.
    /// </summary>
    partial void OnCurrentAddressChanged(string value)
    {
        if (!string.IsNullOrEmpty(value)) ResumeAutoRefreshIfPending();
    }

    /// <summary>Show the bookmark toolbar when there's a live object OR any saved
    /// bookmark exists — so persisted bookmarks are clickable right after connecting,
    /// before the user has navigated anywhere.</summary>
    public bool ShowBookmarkBar => HasData || AnyBookmarkOccupied;

    // Multi-selection snapshot. Updated by LiveWalkerPanel's SelectionChanged
    // handler whenever the DataGrid's SelectedItems changes. Drives Copy CE
    // Field(s) export — everything else (drill-down, copy buttons, edit) acts
    // on the row whose own button was clicked, so multi-select doesn't affect
    // those flows. SelectedField is still the focus anchor for search /
    // bookmark / scroll-to logic.
    private readonly List<LiveFieldValue> _selectedFieldsSnapshot = new();

    // [LW-SEARCH-CLEAR-KEEP] The keyword as it stood before the current change, the match ▲/▼
    // last landed on, and whether a navigation (not the user) is emptying the box.
    private string _previousSearchText = "";
    private LiveFieldValue? _searchStepTarget;
    private bool _clearingSearchForNavigation;
    [ObservableProperty] private int _selectedFieldsCount;

    public bool HasSelectedFields => SelectedFieldsCount > 0;

    public string ExportCeFieldButtonLabel => SelectedFieldsCount > 1
        ? $"Copy CE Fields ({SelectedFieldsCount})"
        : "Copy CE Field";

    partial void OnSelectedFieldsCountChanged(int value)
    {
        OnPropertyChanged(nameof(HasSelectedFields));
        OnPropertyChanged(nameof(ExportCeFieldButtonLabel));
    }

    /// <summary>
    /// Sync the multi-selection snapshot from the DataGrid's SelectedItems
    /// collection. Called by LiveWalkerPanel.FieldGrid_SelectionChanged.
    /// Filters out non-LiveFieldValue entries defensively (Avalonia's
    /// SelectedItems is typed as IList).
    /// </summary>
    public void UpdateSelectedFields(System.Collections.IEnumerable? selectedItems)
    {
        _selectedFieldsSnapshot.Clear();
        if (selectedItems != null)
        {
            foreach (var item in selectedItems)
            {
                if (item is LiveFieldValue f) _selectedFieldsSnapshot.Add(f);
            }
        }
        SelectedFieldsCount = _selectedFieldsSnapshot.Count;
    }

    [ObservableProperty] private string _currentOuterAddr = "";
    [ObservableProperty] private string _currentOuterName = "";
    [ObservableProperty] private string _currentOuterClassName = "";
    [ObservableProperty] private bool _hasParent;
    // UFunction display. _allFunctions holds the unfiltered set received
    // from the DLL; Functions is the user-visible filtered subset rebuilt
    // by ApplyFunctionFilter() whenever the filter text changes. Function
    // counts on UE-derived classes can climb past 200 entries (Character /
    // PlayerController inheritance chains), so the filter is a usability
    // floor — not a perf optimization.
    private readonly List<FunctionInfoModel> _allFunctions = new();
    private Task? _pendingFunctionsLoad;
    [ObservableProperty] private ObservableCollection<FunctionInfoModel> _functions = new();
    /// <summary>Keeps the Functions grid's selection and scroll position across filter edits
    /// [KEYWORD-BOX-VIEW-KEEP]; the panel attaches the grid to it. Keyed on the UFunction
    /// address: a walk of another object of the same class lists new rows for the same
    /// functions.</summary>
    public FilterViewKeeper FunctionsView { get; } = new()
    {
        KeyOf = o => o is FunctionInfoModel f && !string.IsNullOrEmpty(f.Address) ? f.Address : o,
    };
    [ObservableProperty] private bool _hasFunctions;
    [ObservableProperty] private FunctionInfoModel? _selectedFunction;
    [ObservableProperty] private string _functionFilter = "";

    /// <summary>Per-session remembered Functions-filter keywords (LRU) surfaced as
    /// the filter box's AutoCompleteBox suggestions — see <see cref="KeywordSearchMemory"/>.
    /// Separate from the field-search <see cref="SearchHistory"/> memory.</summary>
    private readonly KeywordSearchMemory _functionFilterMemory;
    public ObservableCollection<string> FunctionFilterHistory => _functionFilterMemory.History;

    /// <summary>
    /// Two-way binding for the Functions Expander. Defaults to collapsed
    /// because most navigation in LiveWalker is field-focused; cross-tab
    /// jumps from Interesting Funcs flip this to true via
    /// <see cref="TrySelectFunctionByName"/> so the user lands with the
    /// target function already visible.
    /// </summary>
    [ObservableProperty] private bool _isFunctionsExpanded;

    partial void OnFunctionFilterChanged(string value)
    {
        ApplyFunctionFilter();
        _functionFilterMemory.Schedule(value);
    }

    /// <summary>Clear the function-filter box. Flushes the keyword memory first — the
    /// sibling of what <see cref="ClearFieldSearchForNavigation"/> already does for the
    /// FIELD search box (<c>FlushPendingSearchKeyword</c>), so the function box's
    /// Schedule has its Flush.</summary>
    [RelayCommand]
    private void ClearFunctionFilter()
    {
        _functionFilterMemory.Flush();
        FunctionFilter = "";
    }
    private string _currentClassAddr = "";  // The class whose functions are listed; a container view's owner's

    /// <summary>[LW-CONTAINER-VIEW-CLASSNAME-ACTIONS] The name of the class whose functions are listed, kept beside
    /// <see cref="_currentClassAddr"/>: what INV, AA(Baked) and PIPE name as the class to find an instance of. Not
    /// <see cref="CurrentClassName"/>, which on a container view names the container -- a name no class has.</summary>
    internal string FunctionsClassName { get; private set; } = "";
    private bool _isDefinitionView;  // True when displaying a class/struct definition (no live data)
    private DataTableWalkResult? _cachedDataTableRows;  // Cached DataTable row data

    // CE XML output (not shown in the panel)
    [ObservableProperty] private string _ceXmlOutput = "";
    [ObservableProperty] private bool _showCeXml;

    // Address format
    [ObservableProperty] private int _selectedAddressFormatIndex;
    private AddressFormat AddrFormat => (AddressFormat)SelectedAddressFormatIndex;

    /// <summary>Whether CE XML export should collapse pointer/array nodes.</summary>
    public bool CollapsePointerNodes { get; set; }

    /// <summary>
    /// Whether Copy CE XML / Copy CE Field should collapse the GWorld-&gt;...-&gt;target
    /// pointer spine into a single CE multi-level-pointer entry (base + one folded
    /// node + the target field with its drill-down). LiveWalker-local toggle —
    /// affects only the two clipboard exports, not CSX / .h / AA Script.
    /// </summary>
    [ObservableProperty] private bool _collapseChain;

    /// <summary>Max array element count for inline reading (2^N, default 128).</summary>
    private int _arrayLimit = Constants.DefaultArrayLimit;
    public int ArrayLimit
    {
        get => _arrayLimit;
        set
        {
            if (_arrayLimit == value) return;
            _arrayLimit = value;
            // Auto-refresh current view with new limit
            if (!string.IsNullOrEmpty(CurrentAddress))
                RefreshCommand.Execute(null);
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
            // Auto-refresh current view with new limit
            if (!string.IsNullOrEmpty(CurrentAddress))
                RefreshCommand.Execute(null);
        }
    }

    /// <summary>Max CE DropDownList entries (2^N, default 512), in the CE XML exports and on a +CE enum record.</summary>
    public int DropDownLimit { get; set; } = Constants.DefaultDropDownLimit;

    /// <summary>CE String leaf display length (2^N chars; 16..4096, default 256).
    /// Seeded from the toolbar master; passed to CE XML / CE Field export.</summary>
    public int CeStringLength { get; set; } = Constants.DefaultCeStringLength;

    /// <summary>[CEXML-STRING-CAPACITY] 2026-11-19 Leave exported String records editable in CE (off by default: each
    /// carries a read-only drop-down list). Seeded from the toolbar master; passed to CE XML / CE Field export.</summary>
    public bool CeEditableStrings { get; set; }

    /// <summary>[CEXML-FIND-ENTRY] 2026-12-18 Put a Find entry first in each exported array, map and set group (off by
    /// default). Seeded from the toolbar master; passed to CE XML export.</summary>
    public bool CeFindEntries { get; set; }

    /// <summary>[CEXML-FIND-ENTRY] A flat list with at most this many rows gets no Find entry. Seeded from the toolbar
    /// master; passed to CE XML export.</summary>
    public int CeFindSkipFlatUpTo { get; set; } = CeXmlExportService.CeFindSkipFlatUpToDefault;

    /// <summary>Copy CE Field fabricate count (0 = off). When &gt; 0, Copy CE Field pads a
    /// selected container to this many rows, each laid out like an item it holds, unless
    /// <see cref="FabricateByLiveCount"/> is on. Seeded from the toolbar master; passed ONLY to the Copy CE Field export (not Copy CE XML).</summary>
    public int FabricateArrayCount { get; set; }

    /// <summary>[CEXML-PAD-ROWS] Copy CE Field pads each container by its own item count instead of to
    /// <see cref="FabricateArrayCount"/> rows. Mirrored from the main window's Options.</summary>
    public bool FabricateByLiveCount { get; set; }

    /// <summary>CSX drilldown depth (0 = flat/dummy, up to the slider's 8).
    /// Each extra level can multiply CE XML / CSX output exponentially because every
    /// ObjectProperty hit fans out to its own field tree. The cycle guard keeps UWorld
    /// back-edges from blowing up, and the depth display warms from yellow (4) to deep
    /// red (8) to flag the size impact (<see cref="CsxDrilldownDepthBrush"/>).</summary>
    [ObservableProperty] private int _csxDrilldownDepth;

    // === Locate in GWorld (forward BFS path search) ===
    // User-set search depth (how many pointer hops down from GWorld to look),
    // and live GWorld availability (drives gray-out of the feature).
    [ObservableProperty] private int _gWorldLocateDepth = 7;

    /// <summary>Opt-in deep "Locate in GWorld" (default OFF). When on, the forward
    /// BFS also follows object pointers stored inside one struct-element container
    /// level (TArray&lt;FStruct&gt; etc.) — reaching objects referenced ONLY from a
    /// struct-array element — and a bare value address in a deeply-nested heap
    /// container is attributed to its owner via the deep container scan. Heavier
    /// (reads each struct-array's elements per visited node); the analogue of the
    /// Value Search "Deep" option. The container-scan depth used when on.</summary>
    [ObservableProperty] private bool _gWorldLocateDeep;

    // Container-scan depth handed to find_path when GWorldLocateDeep is on (matches
    // the Value Search deep default; >1 enables the deep target-owner attribution).
    private const int kGWorldDeepContainerDepth = 4;

    /// <summary>Foreground brush for the depth display — default at 0-3, then
    /// warms from yellow (4) through orange to deep red (8) as the export
    /// cost grows. Max is 8.</summary>
    public Avalonia.Media.IBrush CsxDrilldownDepthBrush => CsxDrilldownDepth switch
    {
        >= 8 => Avalonia.Media.SolidColorBrush.Parse("#E02828"),  // deep red — very large output
        7    => Avalonia.Media.SolidColorBrush.Parse("#E04A2C"),  // red-orange
        6    => Avalonia.Media.SolidColorBrush.Parse("#E0702C"),  // orange
        5    => Avalonia.Media.SolidColorBrush.Parse("#E69A17"),  // amber
        4    => Avalonia.Media.SolidColorBrush.Parse("#E6C217"),  // yellow — first warning band
        _    => Avalonia.Media.SolidColorBrush.Parse("#D4D4D4"),  // default 0-3
    };

    partial void OnCsxDrilldownDepthChanged(int value)
        => OnPropertyChanged(nameof(CsxDrilldownDepthBrush));

    // Search
    [ObservableProperty] private string _searchText = "";
    [ObservableProperty] private int _searchMatchCount;
    [ObservableProperty] private bool _hasSearchResults;

    /// <summary>Remembered field-search keywords for this session (LRU, max 8,
    /// longest-valid wins). Drives the search box's AutoCompleteBox suggestions.
    /// Persists across tab switches even though the live <see cref="SearchText"/>
    /// is cleared on switch; lives for the VM (= app session) lifetime.</summary>
    [ObservableProperty] private ObservableCollection<string> _searchHistory = new();

    // Debounce so we only remember a keyword the user has SETTLED on (typing
    // pauses), not every intermediate prefix while typing toward it.
    private Timer? _searchHistoryDebounce;

    // AOBMaker CE Plugin integration
    [ObservableProperty] private bool _isAobMakerAvailable;

    /// <summary>
    /// Per-row hint shown in the Functions DataGrid Notes column. Same
    /// value across every row in the current grid; the column is per-row
    /// in AXAML but the data is VM-level. When AOBMaker is unavailable
    /// the AA(B) shortcut still works (clipboard fallback) but the
    /// in-CE workflow is degraded; this surfaces that to the user without
    /// requiring them to hover for a tooltip.
    /// </summary>
    public string AobMakerNote => IsAobMakerAvailable
        ? ""
        : AobMakerUnavailable.Text(_aobMaker) + " — AA Script export will fall back to clipboard";   // [R7-S7]

    partial void OnIsAobMakerAvailableChanged(bool value)
        => OnPropertyChanged(nameof(AobMakerNote));

    /// <summary>[R7-S12] Publish a probe of the SHARED bridge -- this panel's own, the toolbar ⟳, or the state a send
    /// left -- repainting the note even when the flag is unchanged: the reason may have moved (absent -> busy), and
    /// the note is bound (LiveWalkerPanel.axaml).</summary>
    public void ApplyAobMakerProbe(bool available)
    {
        IsAobMakerAvailable = available;
        OnPropertyChanged(nameof(AobMakerNote));
        AobMakerProbed?.Invoke(available);
    }

    /// <summary>[PROPSEARCH-FREEZE-STALE-AOBMAKER] Every answer <see cref="ApplyAobMakerProbe"/> applies, changed or not,
    /// for the toolbar chip: the flag raises only on a change, so a probe that confirmed it reached nobody else.</summary>
    public event Action<bool>? AobMakerProbed;

    // AOB Symbol toggle for CE XML export. The AOB anchor only makes sense when
    // the Live Walker root is GWorld (the AOB symbol resolves GWorld); from any
    // other root (e.g. "Start from GameEngine" / "Open in Live Walker") the
    // export must use a direct absolute address, so the checkbox is disabled.
    //
    // Split into two values so the checkbox can be PERSISTED without a fallback
    // game silently clobbering the stored choice:
    //   • AobSymbolPreference — the user's remembered INTENT (persisted in
    //     LiveWalkerUiOptions). Only a real checkbox click writes it.
    //   • UseAobSymbol        — the live EFFECTIVE value the checkbox binds to and
    //     the exporter reads = AobSymbolPreference gated by CanUseAobSymbol.
    // When GWorld came from a FALLBACK (no AOB) or the root isn't GWorld the box is
    // force-unchecked (CanUseAobSymbol == false), but the preference is kept intact
    // via the _suppressAobPreferenceCapture guard — so a later game/root where the
    // AOB *is* available restores the user's choice. See ReconcileAobSymbol().
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(CanUseAobSymbol))]
    private bool _useAobSymbol;

    /// <summary>The PERSISTED user intent for the AOB anchor (survives a UI restart via
    /// LiveWalkerUiOptions). Decoupled from the live <see cref="UseAobSymbol"/> so an
    /// automatic force-uncheck (fallback GWorld / non-GWorld root) never erases it.</summary>
    [ObservableProperty]
    private bool _aobSymbolPreference;

    /// <summary>Set while <see cref="ReconcileAobSymbol"/> writes <see cref="UseAobSymbol"/>
    /// programmatically, so <see cref="OnUseAobSymbolChanged"/> below does NOT mistake a
    /// gated re-derive (incl. the fallback force-uncheck) for a user click.</summary>
    private bool _suppressAobPreferenceCapture;

    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(CanUseAobSymbol))]
    private bool _isAobSymbolAvailable;

    /// <summary>True when breadcrumb[0] is the synthetic GWorld root — the only
    /// root for which the AOB anchor is valid. Recomputed from Breadcrumbs on
    /// every change (subscribed in the constructor).</summary>
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(CanUseAobSymbol))]
    private bool _isRootGWorld;

    /// <summary>Gates the AOB checkbox's IsEnabled: the AOB symbol exists AND the
    /// current Live Walker root is GWorld.</summary>
    public bool CanUseAobSymbol => IsAobSymbolAvailable && IsRootGWorld;

    /// <summary>A real checkbox click (the box is only enabled when CanUseAobSymbol)
    /// records the persisted preference. Guarded so ReconcileAobSymbol's programmatic
    /// writes — including the fallback-GWorld force-uncheck — never overwrite it.</summary>
    partial void OnUseAobSymbolChanged(bool value)
    {
        if (_suppressAobPreferenceCapture) return;
        AobSymbolPreference = value;
    }

    /// <summary>Applying the persisted preference (or the user recording a new one) re-derives
    /// the live checkbox against the current gate, so a preference restored at startup shows up
    /// the moment the gate is already open.</summary>
    partial void OnAobSymbolPreferenceChanged(bool value) => ReconcileAobSymbol();

    /// <summary>Re-derive the live <see cref="UseAobSymbol"/> checkbox from the persisted
    /// <see cref="AobSymbolPreference"/> and the current <see cref="CanUseAobSymbol"/> gate,
    /// WITHOUT capturing the write back into the preference. Force-unchecks when the gate is
    /// closed (fallback GWorld / non-GWorld root) yet keeps the preference, and restores it
    /// when the gate re-opens.</summary>
    private void ReconcileAobSymbol()
    {
        bool desired = CanUseAobSymbol && AobSymbolPreference;
        if (UseAobSymbol == desired) return;
        _suppressAobPreferenceCapture = true;
        try { UseAobSymbol = desired; }
        finally { _suppressAobPreferenceCapture = false; }
    }

    // Guess What toggle: fill gaps between known fields with heuristic guesses
    [ObservableProperty] private bool _fillGaps;

    // Memory-record Description opt-ins for Copy CE XML / Copy CE Field. Off by
    // default (Description = bare Name). DescShowOffset appends the node's +offset;
    // DescShowType appends its class / struct / element type. Both honoured by the
    // nested spine + every drilldown node; the folded (Collapse chain) spine honours
    // offset only. Threaded into the CeXmlExportService Generate* calls.
    [ObservableProperty] private bool _descShowOffset;
    [ObservableProperty] private bool _descShowType;

    // Flatten GAS attributes (FGameplayAttributeData) one level in Copy CE XML / Copy CE
    // Field (default OFF). When on, an attribute struct's BaseValue/CurrentValue children
    // are promoted to sibling leaves named "HealthPoint ▸ BaseValue" at the combined offset
    // instead of a nested parent group — fewer nodes, easier to read/edit in CE. Scoped to
    // GameplayAttributeData structs only (CeXmlExportService gates the rest).
    [ObservableProperty] private bool _flattenGasAttributes;

    // Flatten primitive-leaf structs one level in Copy CE XML / Copy CE Field (default OFF).
    // A SUPERSET of Flatten GAS attributes: when on, ANY terminal StructProperty whose entire
    // flattened subtree is primitive inline scalars (int / float / bool / enum) — e.g. FVector,
    // FRotator, a plain {min,max} struct — has its children promoted to sibling leaves at the
    // combined offset instead of a nested group. Structs containing a pointer, string, FName,
    // container, or unresolved nested struct keep their group (CeXmlExportService gates the rest).
    [ObservableProperty] private bool _flattenLeafStructs;

    // Flatten leaf records one level in Copy CE XML / Copy CE Field (default OFF). A SUPERSET of
    // Flatten primitive-leaf structs: also accepts NameProperty and the FString family as leaf
    // children, so save-data "record" structs ({int Score, ERankID Rank, FName MsID, FString
    // PilotName}, incl. those inside a TMap/TArray) flatten fully. No field-count cap — the
    // all-terminal-leaf requirement is the safety gate (CeXmlExportService.IsTerminalLeafField).
    [ObservableProperty] private bool _flattenLeafRecords;

    // Leave out the folder of a drilled object that has only a few simple fields (Copy CE XML / Copy CE Field): each
    // field is written in the pointer's place. How many is CollapseLeafMaxFields. Default OFF.
    [ObservableProperty] private bool _collapseLeafPointers;

    /// <summary>[CEXML-COLLAPSE-FIELDS] The most fields an object may have for <see cref="CollapseLeafPointers"/> to
    /// collapse its pointer. Set in the main window's Options.</summary>
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(CollapseLeafMaxFieldsValue))]
    [NotifyPropertyChangedFor(nameof(CollapseLeafPointersLabel))]
    private int _collapseLeafMaxFields = 1;

    /// <summary>The Options box's view of <see cref="CollapseLeafMaxFields"/>: an emptied box keeps the value in force
    /// (Helpers/NumericInput.cs).</summary>
    public decimal? CollapseLeafMaxFieldsValue
    {
        get => CollapseLeafMaxFields;
        set
        {
            CollapseLeafMaxFields = NumericInput.Coerce(value, CollapseLeafMaxFields, 1, CeXmlExportService.CollapseLeafMaxFieldsMax);
            OnPropertyChanged();
        }
    }

    /// <summary>The switch's name in both menus. It carries the count, which only one of them can change.</summary>
    public string CollapseLeafPointersLabel => CollapseLeafMaxFields <= 1
        ? Res.Get("str.LiveWalker.CollapseLeafPointers")
        : Res.Format("str.LiveWalker.CollapseLeafPointersUpTo", CollapseLeafMaxFields);

    // Alternating row colours for flattened container records (Copy CE XML / Copy CE Field): when
    // a TMap/TArray of records is flattened, each element's rows are tinted by index parity so the
    // records stay separable in CE. Even = struct[0],[2],…; Odd = struct[1],[3],…. Colours are RGB
    // hex "RRGGBB" (null/empty = no colour for that parity → CE theme); converted to CE COLORREF at
    // export. Default: enabled, Even = azure (0080FF, = CE FF8000), Odd = unset. Edited via the
    // "Record Colors…" dialog (FlattenColorDialog); persisted in LiveWalkerUiOptions.
    [ObservableProperty] private bool _flattenColorEnabled = true;
    [ObservableProperty] private string? _flattenColorEven = "0080FF";
    [ObservableProperty] private string? _flattenColorOdd;

    /// <summary>Open the Record Colors editor; the callback writes the picked colours back to the
    /// persisted VM properties. Lives here (not the Options MenuFlyout) because a colour picker
    /// needs more room than a menu item gives.</summary>
    [RelayCommand]
    private void OpenFlattenColors()
        => Views.FlattenColorDialog.ShowFor(
            FlattenColorEnabled, FlattenColorEven, FlattenColorOdd,
            (enabled, even, odd) =>
            {
                FlattenColorEnabled = enabled;
                FlattenColorEven = even;
                FlattenColorOdd = odd;
            });

    // Dedup shared objects in Copy CE XML / Copy CE Field drilldown (default ON).
    // A shared object (e.g. one PlayerState reached from several fields) is expanded
    // ONCE; later references become a flat "(shared)" pointer leaf. Prevents the
    // combinatorial blow-up that otherwise OOMs Copy CE XML on a dense object graph.
    [ObservableProperty] private bool _dedupSharedObjects = true;

    // Skip system/engine asset fields (Widget, SoundBase, Texture, Material, Particle,
    // Niagara, AnimInstance …) when DRILLING into pointer/struct children in Copy CE XML /
    // Copy CE Field (default ON). A CE user rarely watches those. Only the recursively-
    // resolved children are filtered — the top-level fields the user explicitly selected
    // are always kept (CeXmlExportService gates on emit depth). Name-based, conservative:
    // gameplay classes (Actor/Pawn/Character/components/Controller/PlayerState/GameInstance)
    // are never dropped, and a "N system fields hidden" note shows when anything was skipped.
    [ObservableProperty] private bool _excludeSystemComponents = true;

    // AOBMaker CE Plugin detection cooldown (avoids spamming pipe connect on rapid navigation). Environment.TickCount64
    // at the last check, null before the first: on the wall clock a step back would make the time since the last
    // check negative, and nothing would re-check until the clock caught up. [PROPSEARCH-FREEZE-STALE-AOBMAKER]
    private long? _lastAobMakerCheck;
    private static readonly TimeSpan AobMakerCheckCooldown = TimeSpan.FromSeconds(5);

    // Auto-refresh
    [ObservableProperty] private bool _isAutoRefreshing;
    [ObservableProperty] private int _autoRefreshIntervalSec = Constants.DefaultAutoRefreshIntervalSec;

    // ── NumericUpDown façades ────────────────────────────────────────────────
    // [SNAPINTERVAL-2026-08-20] NumericUpDown.Value is decimal? (Avalonia 12.1.1), and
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

    /// <inheritdoc cref="AutoRefreshIntervalSec"/>
    public decimal? AutoRefreshIntervalSecValue
    {
        get => (decimal)AutoRefreshIntervalSec;
        set
        {
            AutoRefreshIntervalSec = NumericInput.KeepCurrentIfEmpty(value, AutoRefreshIntervalSec);
            // Notify UNCONDITIONALLY. A rejected or emptied entry leaves the backing value
            // unchanged, so nothing else would raise a change and the control would keep
            // painting an empty box while a different value was in force.
            // [SNAPINTERVAL-2026-08-20]
            OnPropertyChanged();
        }
    }

    [ObservableProperty] private int _autoRefreshMinSec = Constants.MinAutoRefreshIntervalSec;
    [ObservableProperty] private string _autoRefreshStatusText = "sec";
    private DispatcherTimer? _autoRefreshTimer;
    private DispatcherTimer? _countdownTimer;
    private int _countdownRemaining;
    private bool _isAutoRefreshBenchmarked;
    private bool _isAutoRefreshing_InProgress; // Guard against overlapping refreshes
    // Auto-refresh was ON when something out of the user's control stopped it (pipe
    // disconnect / tab switch). Re-armed by ResumeAutoRefreshIfPending once the panel
    // is rooted on data again — a user untick or a navigation re-root never sets it.
    private bool _autoRefreshResumePending;
    private bool _isEditing; // True while a cell is being edited (suppresses auto-refresh)

    // Bookmark slots (4 fixed slots)
    [ObservableProperty] private ObservableCollection<BookmarkSlot> _bookmarkSlots = new();
    [ObservableProperty] private bool _isBookmarkSaveMode;  // True while waiting for user to pick a slot

    /// <summary>
    /// The spine that the last RE-ROOTING navigation replaced, so Back can put it
    /// back once the user has walked out of the new one. A bookmark load captures it
    /// ("Back after bookmark"), and so does <see cref="NavigateToAddressAsync"/>, which
    /// is the sink for the Go box, the Find Refs owner drill and every cross-tab "Open
    /// in Live Walker" handoff.
    ///
    /// <para>ONE deep, deliberately. Each entry pins a whole crumb list, and a crumb
    /// can hold a container field's element list — the same reason the forward stack
    /// stores name+offset view records rather than live rows. Re-rooting twice
    /// therefore loses the first spine; the cost is bounded rather than growing with
    /// a long session.</para>
    ///
    /// <para>Explicit "start over" actions (Start from GWorld / GameEngine) and the
    /// Locate-in-GWorld re-spine deliberately CLEAR this instead of capturing: the
    /// user asked for a fresh root, so offering a Back into the discarded one would
    /// contradict the button they just pressed.</para>
    /// </summary>
    private SpineSnapshot? _replacedSpine;

    // Per-game bookmark persistence (keyed by PE hash). _bookmarks is null when the
    // store wasn't injected (tests). _activePeHash identifies which game's file to
    // write. _suppressBookmarkPersist gates the save while hydrating slots from disk
    // so the load doesn't immediately re-save.
    private readonly BookmarkStore? _bookmarks;
    private string _activePeHash = "";
    private bool _suppressBookmarkPersist;

    /// <summary>
    /// Raised when the View should scroll the DataGrid to a specific field name.
    /// The View subscribes to this and calls ScrollIntoView on the DataGrid.
    /// </summary>
    public event Action<string>? ScrollToFieldRequested;

    /// <summary>
    /// Raised when the View should scroll the DataGrid to the first search match.
    /// </summary>
    public event Action? ScrollToFirstSearchMatch;

    /// <summary>
    /// Raised when the View should scroll to (and the selection already points
    /// at) a specific field row. Carries the exact object so match navigation
    /// lands on the right row even when field names repeat (container elements).
    /// </summary>
    public event Action<LiveFieldValue>? ScrollFieldIntoView;

    /// <summary>
    /// Raised when the View should scroll the FunctionGrid to a specific
    /// UFunction by name. Used by cross-tab navigation from Interesting
    /// Funcs so the user lands on the correct row even when the function
    /// list scrolls past the visible area.
    /// </summary>
    public event Action<string>? ScrollToFunctionRequested;
    private string _lastScrolledSearchText = "";

    /// <summary>Raised to pivot the selected field's owning class in the
    /// experimental Class Pivot tab (className, fieldName, fieldOffset). The right-click handoff.</summary>
    public event Action<string, string, int>? NavigateToPivot;

    /// <summary>
    /// Raised synchronously while saving a bookmark so the View can report the
    /// DataGrid's topmost visible row (written into the carrier) for scroll restore.
    /// </summary>
    public event Action<ViewAnchorRef>? CaptureViewAnchor;

    /// <summary>
    /// Raised after a bookmark finishes loading, and by Back / a breadcrumb jump: the View
    /// re-selects the saved field rows (matched by name + offset), puts the saved top row
    /// back at the top, and then makes sure the third argument -- the row the user drilled
    /// through, when the navigation came back out of one -- is on screen.
    /// </summary>
    public event Action<IReadOnlyList<BookmarkFieldRef>, BookmarkFieldRef?, BookmarkFieldRef?>? RestoreBookmarkView;

    /// <summary>Raised to show the currently-walked object's related objects
    /// (components, GAS ASC → AttributeSets, Controller↔Pawn) in the Related
    /// tab. Payload = current object address.</summary>
    public event Action<string>? NavigateToRelatedObjects;

    /// <summary>Raised by a field row's "inst" button to open that field's pointed-to
    /// object class in the Instance Finder tab (pre-fill class name + run search).
    /// Payload = class name. Mirrors the Property Search / Interesting Funcs+Props
    /// "inst" handoff (MainWindow switches tab + runs SearchForClassAsync).</summary>
    public event Action<string>? NavigateToInstanceFinder;

    /// <summary>Gates the "Pivot this property" context-menu item — true only when
    /// the experimental Class Pivot tab is available (mirrors the gate).</summary>
    [ObservableProperty] private bool _pivotEnabled;

    /// <summary>Per-field action: pivot the current class on the selected field in
    /// the Class Pivot tab. Inert for synthetic container views (Array/Map/Set/
    /// DataTable labels) — the handoff just reports the class isn't in a snapshot.</summary>
    [RelayCommand]
    private void PivotThis(LiveFieldValue? field)
    {
        field ??= SelectedField;
        if (field == null || string.IsNullOrEmpty(CurrentClassName) || string.IsNullOrEmpty(field.Name))
            return;
        NavigateToPivot?.Invoke(CurrentClassName, field.Name, field.Offset);
    }

    public LiveWalkerViewModel(IDumpService dump, ILoggingService log, IPlatformService platform,
                               IAobMakerBridge? aobMaker = null, BookmarkStore? bookmarks = null)
    {
        _dump = dump;
        _log = log;
        _platform = platform;
        _aobMaker = aobMaker;
        _bookmarks = bookmarks;

        // Functions-filter keyword memory: remember a settled keyword only when it
        // yielded at least one visible function row.
        _functionFilterMemory = new KeywordSearchMemory(() => (FunctionFilter, Functions.Count > 0));

        // Initialize the bookmark slots
        for (int i = 0; i < Constants.BookmarkSlotCount; i++)
            BookmarkSlots.Add(new BookmarkSlot { SlotIndex = i });

        // Keep IsRootGWorld in sync with the breadcrumb root so the AOB option
        // auto-disables whenever the walk root isn't GWorld (Start from
        // GameEngine / Open in Live Walker / etc.). Subscribing here covers every
        // mutation site (Clear/Add on navigate, RemoveAt on Back) at once.
        Breadcrumbs.CollectionChanged += (_, e) =>
        {
            IsRootGWorld = Breadcrumbs.Count > 0 && Breadcrumbs[0].FieldName == "GWorld";

            // Forward-history invalidation rides the same subscription for the same
            // reason: there are well over a dozen crumb-push sites and a handful of
            // Clear sites, and a hand-placed ClearForwardStack() at each would
            // silently miss the NEXT navigation path someone adds. (Don't restate the
            // counts here: they drift, and the drift is the argument.)
            // Add/Reset = a fresh navigation, so any forward history is dead.
            // Remove = Back / a breadcrumb jump, which PUSHES onto the stack and must
            // not clear it. _replayingHistory exempts Back's and Forward's own spine
            // swaps, which are replays of history rather than new navigations.
            if (_replayingHistory) return;
            if (e.Action is NotifyCollectionChangedAction.Add
                         or NotifyCollectionChangedAction.Reset)
                ClearForwardStack();
        };

        // An open cell editor cannot outlive the rows it was opened on. Avalonia tears
        // such an edit down WITHOUT raising CellEditEnded, and CellEditEnded is the ONLY
        // place the view clears IsEditing — so a stranded `true` would silently veto every
        // auto-refresh tick for the rest of the session ([AUTOREFRESH-2026-08-19]).
        // Subscribing to the collection covers every repopulation site at once, for the
        // same reason the Breadcrumbs hook above does: several populate methods set HasData
        // and rebuild the grid without going through UpdateDisplay, and a hand-placed
        // clear at each would miss the next one someone adds.
        HookFieldsRebuild(Fields);
    }

    private ObservableCollection<LiveFieldValue>? _hookedFields;

    private void HookFieldsRebuild(ObservableCollection<LiveFieldValue> fields)
    {
        if (ReferenceEquals(_hookedFields, fields)) return;
        if (_hookedFields != null) _hookedFields.CollectionChanged -= OnFieldsRebuilt;
        _hookedFields = fields;
        fields.CollectionChanged += OnFieldsRebuilt;
    }

    private void OnFieldsRebuilt(object? sender, NotifyCollectionChangedEventArgs e)
    {
        // Reset  == Clear() + re-Add, the full-rebuild branch of UpdateDisplay.
        // Replace == an indexer assignment `Fields[i] = row`. UpdateDisplay's in-place
        //            branch is not one: it copies values onto the surviving rows, raises
        //            nothing, and clears the latch itself [LWREFRESH-2026-08-21]. Replace
        //            stays here because any indexer assignment swaps the row OBJECT out
        //            from under an open editor, which kills the edit just as dead as a
        //            Clear does.
        // Add/Remove are deliberately NOT here: appending a row does not invalidate an
        // editor open on a different one.
        if (e.Action is NotifyCollectionChangedAction.Reset
                     or NotifyCollectionChangedAction.Replace)
            IsEditing = false;
    }

    /// <summary>The collection OBJECT is swapped wholesale by the field-search apply
    /// path, which orphans a subscription made on the previous one — re-hook, and treat
    /// the swap itself as a rebuild.</summary>
    partial void OnFieldsChanged(ObservableCollection<LiveFieldValue> value)
    {
        HookFieldsRebuild(value);
        IsEditing = false;
    }

    /// <summary>[AOBM-EXPORT-SYM-REST] CE's name for the export GWorld was found through, or "" (an AOB, or no game).
    /// The AOB option's anchor when there is no AOB: the three exports root at it instead of an absolute address.</summary>
    private string GWorldExportSymbol => AobMakerActions.CeExportSymbol(_engineState?.GWorldExport ?? "");

    public void SetEngineState(EngineState state)
    {
        _engineState = state;
        _activePeHash = state?.PeHash ?? "";
        // [AOBM-EXPORT-SYM-REST] ...or an export CE resolves by name: the same restart-stable anchor for the option.
        IsAobSymbolAvailable = !string.IsNullOrEmpty(state?.GWorldAob) || GWorldExportSymbol.Length > 0;
    }

    partial void OnIsAobSymbolAvailableChanged(bool value)
    {
        // AOB just became (un)available for this game: a fallback GWorld has no AOB,
        // so the box force-unchecks; a real AOB restores the stored preference. The
        // preference itself is untouched (ReconcileAobSymbol is guarded).
        ReconcileAobSymbol();
    }

    partial void OnIsRootGWorldChanged(bool value)
    {
        // Entering/leaving a GWorld root re-derives the AOB checkbox from the stored
        // preference: force-unchecked off a non-GWorld root (e.g. Start from GameEngine)
        // so a stale check can't drive an AOB export the symbol doesn't anchor, and
        // restored when GWorld is the root again. Preference untouched (guarded).
        ReconcileAobSymbol();
    }

    // Guard so AutoFillGapsRetryAsync can auto-CHECK the Guess? toggle (to reflect
    // that guessing is active) without firing a second redundant re-walk — it already
    // performs the fill_gaps walk itself and returns that result to the caller.
    private bool _suppressFillGapsRefresh;

    partial void OnFillGapsChanged(bool value)
    {
        if (_suppressFillGapsRefresh) return;
        // Toggle triggers refresh to rebuild field list with/without guessed fields
        if (!string.IsNullOrEmpty(CurrentAddress))
            RefreshCommand.Execute(null);
    }

    /// <summary>Set the Guess? (FillGaps) toggle WITHOUT triggering its auto-refresh —
    /// used when a navigation has already produced the gap-filled result.</summary>
    private void SetFillGapsSilently(bool value)
    {
        if (FillGaps == value) return;
        _suppressFillGapsRefresh = true;
        try { FillGaps = value; }
        finally { _suppressFillGapsRefresh = false; }
    }

    /// <summary>Clear error message, status text, and any locate-failure banner
    /// (e.g., at the start of a new operation).</summary>
    private void ClearStatus()
    {
        ClearError();
        StatusText = "";
        LocateFailureMessage = "";
    }

    [RelayCommand]
    private async Task StartFromWorldAsync()
    {
        // Fresh root walk (GWorld actor list) — drop any field-search filter.
        ClearFieldSearchForNavigation();
        try
        {
            ClearStatus();
            IsLoading = true;
            StopAutoRefreshTimer();
            _replacedSpine = null;   // explicit "start over" — see _replacedSpine
            IsBookmarkSaveMode = false;

            var world = await _dump.WalkWorldAsync(Constants.WorldWalkMaxDepth);
            _cachedWorld = world;

            Breadcrumbs.Clear();
            Breadcrumbs.Add(new BreadcrumbItem
            {
                Address = world.WorldAddr,
                Label = "GWorld",
                IsPointerDeref = true,
                FieldOffset = 0,
                FieldName = "GWorld",
            });

            PopulateFromWorld(world);

            // Show DLL-side error if world walk was partial (e.g. PersistentLevel not found)
            if (!string.IsNullOrEmpty(world.Error))
            {
                SetError(new InvalidOperationException(world.Error));
            }
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error("Failed to load GWorld", ex);
        }
        finally
        {
            IsLoading = false;
        }
    }

    /// <summary>
    /// Root the Live Walker on the live GEngine object. The DLL resolves it by a
    /// reflected member (GameViewport), not by class name, so it works across UE
    /// versions / game UGameEngine subclasses. This is a non-GWorld root: the AOB
    /// option stays disabled and CE export anchors on the engine's absolute
    /// (session-only) address. No GWorld-style follow-on features are wired —
    /// the user drills GameInstance / GameViewport / World manually.
    /// </summary>
    [RelayCommand]
    private async Task StartFromGameEngineAsync()
    {
        int reRoot = -1;   // [A4-NAV-BACKFIRST-GRAFT] see ReleaseLeftoverGrid
        try
        {
            ClearStatus();
            IsLoading = true;
            StopAutoRefreshTimer();
            _replacedSpine = null;   // explicit "start over" — see _replacedSpine
            IsBookmarkSaveMode = false;

            var engine = await _dump.ResolveGameEngineAsync();
            if (!engine.Found || string.IsNullOrEmpty(engine.Address))
            {
                StatusText = "GameEngine not found — no live UEngine with a GameViewport (scan first / load a level)";
                _log.Info("StartFromGameEngine: resolve returned no live engine");
                return;
            }

            // Walk the engine as the root. FieldName "GameEngine" marks a
            // non-GWorld root (≠ the "GWorld" / "Custom" markers), so IsRootGWorld
            // stays false and the AOB checkbox disables itself.
            Breadcrumbs.Clear();
            reRoot = ++_reRootGen;
            References.Clear();
            HasReferences = false;
            ClearOwnedObjects();
            await NavigateToAsync(engine.Address, "GameEngine", 0, "GameEngine", isPointer: true,
                                  // Re-roots the walker (Breadcrumbs.Clear() above), so there is
                                  // no parent to be stale against. NOT an oversight.
                                  expectedParent: null);

            var note = engine.GameInstanceOk ? "" : "  (GameInstance null — engine may be mid-boot)";
            StatusText = $"Started from GameEngine ({engine.ClassName}){note}";
            _log.Info($"StartFromGameEngine: {engine.ClassName} @ {engine.Address} " +
                      $"viewportOk={engine.GameViewportOk} instanceOk={engine.GameInstanceOk}");
        }
        catch (Exception ex)
        {
            if (reRoot >= 0) ReleaseLeftoverGrid(reRoot);
            SetError(ex);
            _log.Error("Failed to start from GameEngine", ex);
        }
        finally
        {
            IsLoading = false;
        }
    }

    /// <summary>
    /// True when <paramref name="crumb"/> is the synthetic GWorld actor-list root
    /// (the "Start from GWorld" view). Only this crumb may be re-displayed via
    /// <see cref="PopulateFromWorld"/>. A deeper breadcrumb such as OwningWorld can
    /// resolve to the very same UWorld address, but it was reached through a normal
    /// pointer field and must be walked as an instance — otherwise navigating or
    /// restoring a bookmark to it swaps the saved object for the GWorld actor list
    /// (headed by the world name, e.g. "PLV_game"). The FieldName=="GWorld" marker
    /// is unique to the synthetic root (no UObject field is named "GWorld"); this
    /// mirrors the Breadcrumbs.Count==1 guard the auto-refresh path already uses.
    /// </summary>
    private bool IsGWorldActorListRoot(BreadcrumbItem? crumb) =>
        crumb != null
        && crumb.FieldName == "GWorld"
        && _cachedWorld != null
        && crumb.Address == _cachedWorld.WorldAddr;

    private void PopulateFromWorld(WorldWalkResult world)
    {
        CurrentObjectName = world.WorldName;
        CurrentClassName = "UWorld";
        CurrentAddress = world.WorldAddr;
        HasData = true;
        ShowCeXml = false;
        HasParent = false;
        _isDefinitionView = false;
        CurrentOuterAddr = "";
        CurrentOuterName = "";
        CurrentOuterClassName = "";
        // [LW-BACK-CONTAINER-HEADER-ADDR] Rendered without a walk, and nothing here names the world's class: list no
        // functions rather than the last object's, which PIPE would fire at the world.
        ShowFunctionsOf("", "");

        Fields.Clear();
        _renderedCrumb = CurrentCrumb;   // [A4-NAV-BACKFIRST-GRAFT]

        // The actor list is a PAGE: without the total, a 500-actor page and a 500-actor
        // level would look identical and an actor past the page would simply not be
        // there. ActorTotal < 0 means the array was never read at all -- the DLL sets
        // Error in that case and the caller surfaces it, so say nothing extra here.
        if (world.Truncated && world.ActorTotal > world.ActorCount)
        {
            CurrentObjectName =
                $"{world.WorldName}  ⚠ showing {world.ActorCount:N0} of {world.ActorTotal:N0} actors";
        }

        // Compute base address for FieldAddress display
        ulong worldBase = 0;
        try
        {
            if (!string.IsNullOrEmpty(world.WorldAddr))
                worldBase = Convert.ToUInt64(world.WorldAddr.Replace("0x", "").Replace("0X", ""), 16);
        }
        catch { /* ignore parse failures */ }

        // PersistentLevel as first navigable entry (offset from DLL walk_world response)
        if (!string.IsNullOrEmpty(world.LevelAddr) && world.LevelAddr != "0x0")
        {
            var pLevel = new LiveFieldValue
            {
                Name = world.LevelName ?? "PersistentLevel",
                TypeName = "ObjectProperty",
                Offset = world.LevelOffset,
                Size = 8,
                PtrAddress = world.LevelAddr,
                PtrName = world.LevelName ?? "PersistentLevel",
                PtrClassName = "ULevel",
            };
            if (worldBase != 0)
                pLevel.FieldAddress = $"0x{worldBase + (ulong)world.LevelOffset:X}";
            Fields.Add(pLevel);
        }

        // Each actor as a navigable entry.
        //
        // HasNoParentOffset, and it is not cosmetic: these rows are RECONSTRUCTED from
        // each actor's Outer, because ULevel::Actors carries no UPROPERTY — there is
        // no offset from UWorld to an actor, and no element index
        // either. Offset 0 here is "unknown", not "at +0", and a CE pointer chain that
        // believes it emits [UWorld + 0] = the world's VTABLE POINTER. The same hop
        // built by Locate-in-GWorld is marked the same way (PathStepToBreadcrumbs
        // stamps FieldOffset = -1 for a "LevelActor" step); without the marker every
        // export through this list would be silently wrong.
        //
        // Components hang off their actor and are found the same way, so they inherit it.
        foreach (var actor in world.Actors)
        {
            Fields.Add(new LiveFieldValue
            {
                Name = actor.Name,
                TypeName = "ObjectProperty",
                Offset = 0,
                HasNoParentOffset = true,
                Size = 8,
                PtrAddress = actor.Address,
                PtrName = actor.Name,
                PtrClassName = actor.ClassName,
            });

            // Components as indented sub-entries
            foreach (var comp in actor.Components)
            {
                Fields.Add(new LiveFieldValue
                {
                    Name = $"  {actor.Name}.{comp.Name}",
                    TypeName = "ObjectProperty",
                    Offset = 0,
                    HasNoParentOffset = true,
                    Size = 8,
                    PtrAddress = comp.Address,
                    PtrName = comp.Name,
                    PtrClassName = comp.ClassName,
                });
            }
        }
    }

    /// <summary>
    /// When <paramref name="parent"/> is a Map container view, the per-element
    /// value offset (aligned value offset, falling back to key size) — exactly
    /// the offset <see cref="PopulateMapContainerFields"/> uses to place each
    /// element's value inside the TPair. A drilled Map value's raw field offset
    /// is only the element-base offset (index*stride); adding this lands the
    /// CE/CSX pointer chain on the value rather than valueOffset bytes short.
    /// Returns 0 for any non-map parent (direct struct fields and struct/set
    /// array elements have value == element base), so it is a safe additive
    /// correction to a drilled breadcrumb's FieldOffset.
    /// </summary>
    internal static int MapValueDrillOffset(BreadcrumbItem? parent)
    {
        if (parent is { IsContainerView: true, ContainerField: { } cf }
            && cf.MapCount > 0 && !string.IsNullOrEmpty(cf.MapKeyType))
        {
            return ContainerGeometry.MapValueOffsetOf(cf);
        }
        return 0;
    }

    [RelayCommand]
    private async Task NavigateToFieldAsync(LiveFieldValue? field)
    {
        if (field == null || !field.IsNavigable) return;
        // [A4-NAV-BACKFIRST-GRAFT] Before ANY write below (the scroll hint and view state land on
        // the current crumb, which is not this row's level).
        if (IsRowOfALevelAlreadyLeft(field)) { RefuseRowOfALevelAlreadyLeft(field, "Field"); return; }

        // Re-check AOBMaker CE Plugin availability (detects CE start/close, cooldown-throttled)
        TryCheckAobMaker();

        try
        {
            ClearStatus();
            IsLoading = true;

            // Capture the parent AT GESTURE TIME, not after the walk. A post-await check
            // alone only catches "drill first, Back second"; the reverse ordering commits
            // its damage synchronously before the await ever returns. The same rule as
            // ClassStructViewModel._loadId: the ticket is claimed at GESTURE time.
            var parentAtGesture = CurrentCrumb;

            // Save the clicked field name on the current breadcrumb for scroll restoration on Back
            if (Breadcrumbs.Count > 0)
                Breadcrumbs[^1].ScrollHintFieldName = field.Name;
            // Full view state too (selection + scroll anchor) — the richer rung of
            // the restore ladder. ScrollHintFieldName above stays as the fallback
            // for crumbs that never get captured.
            CaptureCrumbViewState(field);

            // CE/CSX chain offsets are relative to the parent's RESOLVED address.
            // When drilling a Map element's VALUE, the parent (the Map container
            // view) resolves to the element-storage base, but the value sits at
            // +valueOffset inside each element (the key is at the front of the
            // TPair). field.Offset is only the element-base offset (index*stride),
            // so the breadcrumb must carry the FULL offset to the value or every
            // child lands valueOffset bytes short (the off-by-8 on FName-keyed
            // maps). Zero for non-map parents, so other navigation is unchanged.
            //
            // A row with no parent offset (a GWorld actor-list entry) carries the -1
            // sentinel instead. -1 is the established marker for "this hop cannot be
            // reproduced by a forward offset" — PathStepToBreadcrumbs stamps it, and
            // BuildAaScript's gworldWalkable gate refuses it (CeXmlExportService.IsUnchainableHop). Adding
            // MapValueDrillOffset to it would turn the sentinel back into a number.
            int navOffset = field.HasNoParentOffset
                ? -1
                : field.Offset + MapValueDrillOffset(
                    Breadcrumbs.Count > 0 ? Breadcrumbs[^1] : null);

            if (!string.IsNullOrEmpty(field.PtrAddress) && field.PtrAddress != "0x0")
            {
                // ObjectProperty navigation (pointer dereference). [CEXML-HANDLE-HOP] A weak / soft / lazy or
                // delegate row navigates to the object the DLL resolved, but its slot is not that address.
                await NavigateToAsync(field.PtrAddress, field.Name, navOffset, field.Name, isPointer: true,
                                      expectedParent: parentAtGesture,
                                      isHandleHop: field.PtrViaHandle
                                                   || CeXmlExportService.IsHandleSlotType(field.TypeName));
            }
            else if (!string.IsNullOrEmpty(field.StructDataAddr) && field.StructDataAddr != "0x0")
            {
                // StructProperty navigation: walk struct data using its class
                var result = await _dump.WalkInstanceAsync(field.StructDataAddr, field.StructClassAddr, arrayLimit: ArrayLimit, previewLimit: PreviewLimit, fillGaps: FillGaps);
                result = await AutoFillGapsRetryAsync(result, field.StructDataAddr, field.StructClassAddr);
                var displayName = !string.IsNullOrEmpty(field.StructTypeName)
                    ? $"{field.Name} ({field.StructTypeName})"
                    : field.Name;

                // Same staleness window as the pointer branch above — two awaits happened
                // between the gesture and this append, and navOffset was computed from the
                // parent BEFORE them.
                if (!IsStillOnParent(parentAtGesture))
                {
                    StatusText = $"Navigation superseded — '{field.Name}' was discarded (you moved while it loaded).";
                    _log.Info($"NAV✕Struct {field.Name} discarded: parent changed during the walk");
                    return;
                }

                // DataTable row navigation: the uint8* is a pointer that needs dereference,
                // not an inline struct. Set IsPointerDeref=true for correct CE XML pointer chain.
                var isDataTableRow = Breadcrumbs.Count > 0 && Breadcrumbs[^1].IsDataTableView;

                Breadcrumbs.Add(new BreadcrumbItem
                {
                    Address = field.StructDataAddr,
                    Label = displayName,
                    ClassAddr = field.StructClassAddr,
                    FieldOffset = navOffset,
                    FieldName = field.Name,
                    TargetClassName = field.StructTypeName,
                    IsPointerDeref = isDataTableRow,
                });
                _log.Info($"NAV→Struct {field.Name} addr={field.StructDataAddr} off={FormatCrumbOffset(navOffset)} dtRow={isDataTableRow} | BC={FormatBreadcrumbTrace()}");
                UpdateDisplay(result);
            }
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error($"Failed to navigate to {field.Name}", ex);
        }
        finally
        {
            IsLoading = false;
        }
    }

    /// <summary>[FIXED-ARRAY-PAST-FIRST-2026-12-23] The fixed arrays whose values are listed, by the class and place of
    /// the property: open in one object, open in the next of its kind and after Refresh or Back.</summary>
    private readonly HashSet<(string Class, string Name, int Offset)> _openFixedArrays = new();

    /// <summary>The rows of a walk as the grid lists them: an open fixed array is followed by its values, which are
    /// fields of the same object.</summary>
    private List<LiveFieldValue> RowsToShow(InstanceWalkResult result)
    {
        foreach (var f in result.Fields)
            if (f.IsFixedArray)
                f.IsFixedArrayOpen = _openFixedArrays.Contains((result.ClassName, f.Name, f.Offset));
        if (!result.Fields.Any(f => f.IsFixedArrayOpen)) return result.Fields;
        var rows = new List<LiveFieldValue>();
        foreach (var f in result.Fields)
        {
            rows.Add(f);
            if (f.IsFixedArrayOpen) rows.AddRange(f.FixedElements ?? new());
        }
        return rows;
    }

    /// <summary>List a fixed array's values under its row, or put them away.</summary>
    [RelayCommand]
    private void ToggleFixedArray(LiveFieldValue? field)
    {
        if (field is not { IsFixedArray: true }) return;
        if (IsRowOfALevelAlreadyLeft(field)) { RefuseRowOfALevelAlreadyLeft(field, "Fixed array"); return; }
        int at = Fields.IndexOf(field);
        if (at < 0) return;
        if (!field.IsFixedArrayOpen)
        {
            OpenFixedArray(field, at);
            var cut = ContainerTruncation.StatusLine(field.FixedElements?.Count ?? 0, field.FixedCount);
            if (cut.Length > 0) StatusText = cut;
            return;
        }
        // The selection goes with the rows it was on, or the grid would pick a neighbour for it.
        if (SelectedField is { IsFixedElement: true } selected && field.FixedElements?.Any(
                e => e.Offset == selected.Offset && e.Name == selected.Name) == true)
            SelectedField = field;
        _openFixedArrays.Remove((CurrentClassName, field.Name, field.Offset));
        field.IsFixedArrayOpen = false;
        while (at + 1 < Fields.Count && Fields[at + 1].IsFixedElement) Fields.RemoveAt(at + 1);
        RemarkSearchMatches();
    }

    private void OpenFixedArray(LiveFieldValue field, int at)
    {
        _openFixedArrays.Add((CurrentClassName, field.Name, field.Offset));
        field.IsFixedArrayOpen = true;
        foreach (var value in field.FixedElements ?? new()) Fields.Insert(++at, value);
        RemarkSearchMatches();
    }

    private void RemarkSearchMatches()
    {
        SearchMatchCount = MarkSearchMatches(Fields, SearchText);
        HasSearchResults = SearchMatchCount > 0;
    }

    /// <summary>The value of a fixed array that <paramref name="wanted"/> means, listed if it was not. Null when no
    /// array on screen has it.</summary>
    private LiveFieldValue? ShowFixedElement(Func<LiveFieldValue, bool> wanted, bool pastFirstOnly = false)
    {
        for (int at = 0; at < Fields.Count; at++)
        {
            var array = Fields[at];
            int nth = array.FixedElements?.FindIndex(e => wanted(e)) ?? -1;
            if (nth < 0 || (pastFirstOnly && nth == 0)) continue;
            if (!array.IsFixedArrayOpen) OpenFixedArray(array, at);
            return Fields.ElementAtOrDefault(at + 1 + nth);
        }
        return null;
    }

    /// <summary>List the values that rows remembered by name and offset are, so the view can find them again.</summary>
    private void ShowFixedElementsOf(IEnumerable<BookmarkFieldRef>? rows, params BookmarkFieldRef?[] more)
    {
        foreach (var row in (rows ?? Enumerable.Empty<BookmarkFieldRef>()).Concat(more.OfType<BookmarkFieldRef>()).ToList())
            ShowFixedElement(f => f.Offset == row.Offset && f.Name == row.Name);
    }

    [RelayCommand]
    private Task NavigateToContainerAsync(LiveFieldValue? field) => DrillContainerAsync(field, rereadFirst: true);

    /// <param name="rereadFirst">Re-read the container row from the live object before opening it
    /// (<see cref="RereadContainerRowAsync"/>). False ONLY for a row the walk UpdateDisplay applied a
    /// moment ago — see <see cref="TryDrillIntoMatchedContainer"/>.</param>
    private async Task DrillContainerAsync(LiveFieldValue? field, bool rereadFirst)
    {
        if (field == null || !field.IsContainerNavigable) return;
        // [A4-NAV-BACKFIRST-GRAFT] Same window as NavigateToFieldAsync, same place: before the
        // scroll-hint and view-state writes.
        if (IsRowOfALevelAlreadyLeft(field)) { RefuseRowOfALevelAlreadyLeft(field, "Container"); return; }

        // Drilling into a container shows different data (its elements) — the
        // field-search keyword no longer applies. (This path rebuilds Fields via
        // Populate*ContainerFields, bypassing UpdateDisplay's own clear.)
        ClearFieldSearchForNavigation();

        try
        {
            ClearStatus();
            IsLoading = true;

            // Save scroll hint on current breadcrumb
            if (Breadcrumbs.Count > 0)
                Breadcrumbs[^1].ScrollHintFieldName = field.Name;
            CaptureCrumbViewState(field);

            bool isDataTable = field.DataTableRowCount > 0 && _cachedDataTableRows != null;
            bool reread = true;
            if (!isDataTable && rereadFirst)
            {
                // [P4-CONTAINER-BASE] Re-read the container from the live object first: its data
                // address may have moved since the grid was walked. See RereadContainerRowAsync.
                var gestureCrumb = CurrentCrumb;
                reread = await RereadContainerRowAsync(field);
                if (!IsStillOnParent(gestureCrumb))
                {
                    StatusText = $"Navigation superseded — '{field.Name}' was discarded (you moved while it loaded).";
                    _log.Info($"NAV✕Container {field.Name} discarded: parent changed during the re-read");
                    return;
                }
                if (!field.IsContainerNavigable)
                {
                    StatusText = $"'{field.Name}' is empty now — nothing to open.";
                    return;
                }
            }

            if (isDataTable)
            {
                NavigateToDataTableContainer(field, _cachedDataTableRows!);
            }
            else if (field.ArrayCount > 0 && !string.IsNullOrEmpty(field.ArrayInnerType))
            {
                await NavigateToArrayContainerAsync(field, inlineIsCurrent: reread);   // [R7-D-07]
            }
            else if (field.MapCount > 0 && !string.IsNullOrEmpty(field.MapKeyType))
            {
                NavigateToMapContainer(field);
            }
            else if (field.SetCount > 0 && !string.IsNullOrEmpty(field.SetElemType))
            {
                NavigateToSetContainer(field);
            }

            // Said AFTER the drill, and appended: the drill's own truncation notice would otherwise
            // overwrite it, and the user would never learn these are the last-read values.
            if (!reread)
            {
                var warn = $"⚠ Could not re-read '{field.Name}' before opening it — showing the values from the last refresh.";
                StatusText = string.IsNullOrEmpty(StatusText) ? warn : $"{StatusText} — {warn}";
            }
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error($"Failed to navigate to container {field.Name}", ex);
        }
        finally
        {
            IsLoading = false;
        }
    }

    /// <summary>
    /// Re-read a container row from the live object just before drilling into it, and copy the
    /// fresh values ONTO the row. [P4-CONTAINER-BASE]
    /// </summary>
    /// <remarks>
    /// <para>A container's DATA pointer moves when it reallocates, and every element address the
    /// drill builds comes from it — for a map or a set, also from the stride and value offset
    /// published beside it. The row holds whatever the grid's last walk said, which with Auto off
    /// can be long ago. Drilled as it stands, the drill would show current values (a scalar array's
    /// elements are re-fetched DLL-side) next to addresses in the freed allocation, and an inline edit
    /// would write into freed heap and still print "Written".</para>
    /// <para>This is the re-walk <see cref="RefreshAsync"/>'s container branch already does. Copying
    /// onto the row (rather than drilling a detached copy) keeps the grid row, the crumb's
    /// <c>ContainerField</c> and the element view on ONE reading. The walk must answer for the
    /// same object (address and class) and the same row (Name, Offset, TypeName, Size); otherwise,
    /// or if the walk fails, this returns false and the caller opens what the row already held and
    /// SAYS so.</para>
    /// </remarks>
    private async Task<bool> RereadContainerRowAsync(LiveFieldValue field)
    {
        var addr = CurrentAddress;
        if (string.IsNullOrEmpty(addr)) return false;
        string? classAddr = Breadcrumbs.Count > 0 && !string.IsNullOrEmpty(Breadcrumbs[^1].ClassAddr)
            ? Breadcrumbs[^1].ClassAddr : null;
        // The same hard deadline RefreshAsync puts on this walk: a recycled object can hang it.
        using var timeoutCts = new CancellationTokenSource(
            TimeSpan.FromMilliseconds(Constants.LiveWalkerRefreshTimeoutMs));
        try
        {
            var result = await _dump.WalkInstanceAsync(addr, classAddr, arrayLimit: ArrayLimit,
                                                       previewLimit: PreviewLimit, fillGaps: FillGaps,
                                                       ct: timeoutCts.Token);
            bool sameObject = ParseHexAddr(result.Address) != 0
                && ParseHexAddr(result.Address) == ParseHexAddr(addr)
                && string.Equals(result.ClassName, CurrentClassName, StringComparison.Ordinal);
            var fresh = sameObject
                ? FixedArrays.WithElements(result.Fields).FirstOrDefault(f => f.Offset == field.Offset && f.Size == field.Size
                      && string.Equals(f.Name, field.Name, StringComparison.Ordinal)
                      && string.Equals(f.TypeName, field.TypeName, StringComparison.Ordinal))
                : null;
            if (fresh != null)
            {
                // A raw walk row carries no FieldAddress — only UpdateDisplay and the Populate*
                // helpers stamp one — and CopyLiveValuesFrom takes it unconditionally, which blanked
                // the grid row's Address (and its Hex / +CE) whenever the row stayed on screen: the
                // container emptied, or the drill threw. Same object, same Offset: the row's own
                // address is the right one by construction.
                fresh.FieldAddress = field.FieldAddress;
                field.CopyLiveValuesFrom(fresh);
                return true;
            }
            _log.Warn($"Drill: could not re-read '{field.Name}' at {addr} — opening the last-read values");
        }
        catch (OperationCanceledException) when (timeoutCts.IsCancellationRequested)
        {
            _log.Warn($"Drill: re-read of '{field.Name}' at {addr} timed out — opening the last-read values");
        }
        catch (Exception ex) when (ex is not OperationCanceledException)
        {
            _log.Warn($"Drill: re-read of '{field.Name}' at {addr} failed ({ex.Message}) — opening the last-read values");
        }
        return false;
    }

    /// <summary>
    /// [LEAD-BOOKMARK-SAMECLASS-RECYCLE] Is the bookmark's leaf, walked at its saved address, still the
    /// object it saved? A UObject leaf answers by its own name. A struct leaf (a crumb with a struct class) has no name
    /// of its own -- an inline struct's is its crumb label, which the saved name always equals, and a DataTable row's
    /// is the DLL's guess over the row's bytes -- so it answers through the nearest object crumb above it, whose label
    /// is that object's walked name. A synthetic root's label (GWorld / GameEngine) names no object, and a container
    /// view is not an object.
    /// </summary>
    private async Task<bool> SavedLeafIsStillTheSameAsync(BreadcrumbItem leaf, string savedObjectName)
    {
        if (string.IsNullOrEmpty(leaf.ClassAddr))
            return string.Equals(CurrentObjectName, savedObjectName, StringComparison.Ordinal);
        for (int i = Breadcrumbs.Count - 2; i >= 0; i--)
        {
            var c = Breadcrumbs[i];
            if (c.IsContainerView || !string.IsNullOrEmpty(c.ClassAddr)) continue;
            if (c.FieldName is "GWorld" or "GameEngine") return true;
            var holder = await _dump.WalkInstanceAsync(c.Address, null, arrayLimit: 1, previewLimit: 0);
            return GoneObjectStatus(holder) is null && string.Equals(holder.Name, c.Label, StringComparison.Ordinal);
        }
        return true;   // nothing above it to ask
    }

    /// <summary>The last re-entry re-check. It runs after the navigation that started it has returned, so Back and
    /// Forward are not held for an owner walk (up to the refresh timeout on a recycled object); a caller that must see
    /// it finish -- a test -- awaits this.</summary>
    internal Task ReentryRecheck { get; private set; } = Task.CompletedTask;

    /// <summary>Start the re-check without waiting for it.</summary>
    private void StartReentryRecheck(BreadcrumbItem bc) => ReentryRecheck = RecheckReenteredContainerAsync(bc);

    /// <summary>
    /// [LEAD-LW-BACK-CACHED-ELEMENTS] A container view re-entered without a walk renders the crumb's held reading, made
    /// at the drill or the last refresh inside the view, and a container that changed since leaves it stale. The owner
    /// is read once: when the container changed (<see cref="ContainerChanged"/>), or the owner is gone, is another
    /// object or lost the field, the reading is rendered through <see cref="ApplyOwnerReadingAsync"/>, which also
    /// stores it on the crumb or drops the rows and says why; otherwise the held render, and the scroll it restored,
    /// stand.
    /// </summary>
    private async Task RecheckReenteredContainerAsync(BreadcrumbItem bc)
    {
        // A DataTable view's rows are walked by their own call, and a synthetic crumb was just re-read.
        var held = bc.ContainerField;
        if (held == null || bc.IsDataTableView || string.IsNullOrEmpty(bc.Address)
            || !ReferenceEquals(CurrentCrumb, bc)) return;
        // A refresh started since is the newer reading of this same view.
        int refresh = _refreshSeq;
        bool Superseded() => !ReferenceEquals(CurrentCrumb, bc) || refresh != _refreshSeq;
        string? ownerClassAddr = Breadcrumbs.Count >= 2 && !string.IsNullOrEmpty(Breadcrumbs[^2].ClassAddr)
            ? Breadcrumbs[^2].ClassAddr : null;
        using var timeoutCts = new CancellationTokenSource(
            TimeSpan.FromMilliseconds(Constants.LiveWalkerRefreshTimeoutMs));
        try
        {
            var owner = await _dump.WalkInstanceAsync(bc.Address, ownerClassAddr, arrayLimit: ArrayLimit,
                                                      previewLimit: PreviewLimit, fillGaps: FillGaps,
                                                      ct: timeoutCts.Token);
            if (Superseded()) return;   // moved on while it read
            var fresh = FixedArrays.WithElements(owner.Fields).FirstOrDefault(f => f.Offset == held.Offset
                && string.Equals(f.Name, held.Name, StringComparison.Ordinal)
                && string.Equals(f.TypeName, held.TypeName, StringComparison.Ordinal));
            // A gone owner and a missing field are renders too: the shared render drops the rows and says why.
            if (GoneObjectStatus(owner) is null && fresh != null && !ContainerChanged(held, fresh)) return;
            _log.Info($"NAV re-entered '{held.Name}': its owner or container changed since it was read — rendering the new reading");
            await ApplyOwnerReadingAsync(bc, owner, SelectedField?.Name, SelectedField?.Offset ?? int.MinValue,
                                         Superseded, timeoutCts.Token);
        }
        catch (OperationCanceledException) when (timeoutCts.IsCancellationRequested)
        {
            _log.Warn($"NAV re-entered '{held.Name}': the owner re-read timed out — showing the held reading");
        }
        catch (Exception ex) when (ex is not OperationCanceledException)
        {
            _log.Warn($"NAV re-entered '{held.Name}': the owner re-read failed ({ex.Message}) — showing the held reading");
        }
    }

    /// <summary>
    /// Render a container view from a fresh reading of its owner: Refresh inside the view, and the re-entry re-check
    /// once it finds the container changed. It renders what it is given and does not clear the status line, so a
    /// navigation's own line stands beside what this adds.
    /// </summary>
    private async Task ApplyOwnerReadingAsync(BreadcrumbItem containerBc, InstanceWalkResult parentResult,
                                              string? keepFieldName, int keepFieldOffset, Func<bool> superseded,
                                              CancellationToken ct)
    {
        // [WALK-NULLCLASS-SILENT] A parent with no object to read carries no fields, so the match below would
        // find nothing and leave the element rows on screen under a blank status, still editable, their
        // addresses in memory the game may have freed. Say what a walk of that object says, and leave no row
        // to edit.
        if (GoneObjectStatus(parentResult) is { } gone)
        {
            StatusText = gone;
            SelectedField = null;   // detach before clearing the selection-bound grid
            Fields.Clear();         // fires OnFieldsRebuilt -> clears any stranded IsEditing latch
            _log.Warn($"Container view: the parent {containerBc.Address} is {GoneVerdict(parentResult)} — dropped its element rows");
            return;
        }

        // [LEAD-BOOKMARK-SAMECLASS-RECYCLE] The address may hold another object now -- another instance
        // of the class, or another class with a same-named field -- and a match by field name and offset would render
        // its container as this one's. The crumb knows its owner's class, and a UObject owner's name (an owner crumb
        // with a struct class is a struct, whose walked "name" is a guess over its bytes). Checked before the reading
        // is adopted below.
        var ownerCrumb = Breadcrumbs.Count >= 2 && ReferenceEquals(Breadcrumbs[^1], containerBc) ? Breadcrumbs[^2] : null;
        bool classDiffers = !string.IsNullOrEmpty(containerBc.OwnerClassAddr) && ParseHexAddr(parentResult.ClassAddr) != 0
                            && ParseHexAddr(parentResult.ClassAddr) != ParseHexAddr(containerBc.OwnerClassAddr);
        bool nameDiffers = ownerCrumb != null && string.IsNullOrEmpty(ownerCrumb.ClassAddr)
                           && !string.IsNullOrEmpty(containerBc.OwnerName)
                           && !string.Equals(parentResult.Name, containerBc.OwnerName, StringComparison.Ordinal);
        if (classDiffers || nameDiffers)
        {
            StatusText = ContainerOwnerReplacedText(parentResult.Name, containerBc.OwnerName,
                                                    containerBc.ContainerField?.Name ?? containerBc.FieldName);
            SelectedField = null;
            Fields.Clear();
            _log.Warn($"Container view: {containerBc.Address} holds {parentResult.Name} ({parentResult.ClassName}), not "
                      + $"{containerBc.OwnerName} ({containerBc.OwnerClassName}) — dropped its element rows");
            return;
        }

        // Find the container field by name and offset in the fresh result. Use the live
        // ContainerField identity when present, else the crumb's own field name+offset.
        var matchName   = containerBc.ContainerField?.Name   ?? containerBc.FieldName;
        var matchOffset = containerBc.ContainerField?.Offset ?? containerBc.FieldOffset;
        var updatedField = FixedArrays.WithElements(parentResult.Fields)
            .FirstOrDefault(f => f.Name == matchName && f.Offset == matchOffset);

        // [LEAD-LW-BACK-CACHED-ELEMENTS] An owner that no longer has the field leaves the rows with
        // nothing behind them, as a gone owner does, and is said the same way.
        if (updatedField == null)
        {
            StatusText = ContainerFieldGoneText(matchName, parentResult.Name);
            SelectedField = null;
            Fields.Clear();
            _log.Warn($"Container view: {containerBc.Address} has no '{matchName}' at +0x{matchOffset:X} now — dropped its element rows");
            return;
        }

        {
            // [WALK-REFRESH-SCALAR-SHRINK] Show what the drill would show now, and say what the drill would say.
            // The parent walk's inline preview is cut at min(Array Limit, 4,096); a scalar array is re-fetched
            // in full by the drill, so rendering that preview would shrink the view to the slider (and an edited
            // element [N >= Array Limit] would vanish right after "Written").
            // [LW-EMPTIED-CONTAINER-REFRESH] Kinds as RepopulateContainerView keys them: a count of 0 is a
            // container emptied since the drill, and its crumb says so too.
            string? label = null;
            var status = "";
            if (updatedField.ArrayCount >= 0 && !string.IsNullOrEmpty(updatedField.ArrayInnerType))
            {
                // Walked just now, at the slider's current value.
                var (elements, requested, total) = await ReadArrayViewElementsAsync(
                    updatedField, containerBc.Address, inlineIsCurrent: true, ct);
                if (superseded()) return;
                // The field carries this reading whole: the rows, and the count they were read at.
                updatedField.ArrayElements = elements;
                updatedField.ArrayCount = total;
                label = ArrayViewLabel(updatedField, elements.Count);
                status = ArrayViewStatus(elements.Count, updatedField.ArrayCount, requested);
            }
            else if (updatedField.MapCount >= 0 && !string.IsNullOrEmpty(updatedField.MapKeyType))
            {
                label = MapViewLabel(updatedField);
                status = ContainerTruncation.StatusLine(updatedField.MapElements?.Count ?? 0, updatedField.MapCount);
            }
            else if (updatedField.SetCount >= 0 && !string.IsNullOrEmpty(updatedField.SetElemType))
            {
                label = SetViewLabel(updatedField);
                status = ContainerTruncation.StatusLine(updatedField.SetElements?.Count ?? 0, updatedField.SetCount);
            }

            // Only an in-session crumb takes this reading. A path-synthetic crumb's null ContainerField is what
            // marks it as one -- re-hydrated from a live walk, not held -- so it keeps that null and its bare name.
            if (label != null && containerBc.ContainerField is { } heldField)
            {
                // A walk row carries no FieldAddress (UpdateDisplay stamps it). Same parent, same offset:
                // the held one is still the right address by construction.
                if (string.IsNullOrEmpty(updatedField.FieldAddress))
                    updatedField.FieldAddress = heldField.FieldAddress;
                containerBc.ContainerField = updatedField;
                containerBc.Label = label;
            }
            // Beside a line the caller's own action set, not over it.
            if (status.Length > 0)
                StatusText = BesideStatus(StatusText, status);

            // [LW-BACK-CONTAINER-HEADER-ADDR] The owner was just walked, so its class is known even on a crumb
            // that never had it.
            if (!string.IsNullOrEmpty(parentResult.ClassAddr))
            {
                containerBc.OwnerClassAddr = parentResult.ClassAddr;
                containerBc.OwnerClassName = parentResult.ClassName;
                containerBc.OwnerName = OwnerViewName(Breadcrumbs.Count >= 2 ? Breadcrumbs[^2] : null,
                                                      parentResult.Name);
            }
            RepopulateContainerView(updatedField);
            RestoreSelectedField(keepFieldName, keepFieldOffset);
        }
    }

    /// <summary>The CE export status line's clause for the AOB fallback and the container-limit warning. They are about
    /// different things, so each is said: the AOB note must not replace the limit warning, or a cut export says
    /// nothing about the cut [LEAD-DT-EXPORT-64ROWS].</summary>
    internal static string ExportStatusExtra(string? aobFallbackWarn, string? limitWarn)
        => (aobFallbackWarn != null ? " " + aobFallbackWarn : "") + (limitWarn != null ? " " + limitWarn : "");

    /// <summary>A status clause after the line already shown, or alone when there is none.</summary>
    private static string BesideStatus(string? current, string clause)
        => string.IsNullOrEmpty(current) ? clause : current + " — " + clause;

    /// <summary>[LEAD-LW-BACK-CACHED-ELEMENTS] Did a container change between two readings of its row: moved, resized,
    /// or a pointer element now aiming elsewhere, which a slot rewritten in place does without
    /// either? Compared over the elements both readings hold; a scalar value that changed is not a change here, as a
    /// live value changes every frame and a held view of it is display, not an address.</summary>
    internal static bool ContainerChanged(LiveFieldValue held, LiveFieldValue fresh)
    {
        static bool Differ(string a, string b) => ParseHexAddr(a) != ParseHexAddr(b);
        if (!string.IsNullOrEmpty(held.ArrayInnerType))
        {
            if (Differ(held.ArrayDataAddr, fresh.ArrayDataAddr) || held.ArrayCount != fresh.ArrayCount) return true;
            var now = fresh.ArrayElements?.ToDictionary(e => e.Index, e => e.PtrAddress);
            return now != null && held.ArrayElements != null && held.ArrayElements.Any(e =>
                now.TryGetValue(e.Index, out var p) && Differ(e.PtrAddress, p));
        }
        if (!string.IsNullOrEmpty(held.MapKeyType))
        {
            if (Differ(held.MapDataAddr, fresh.MapDataAddr) || held.MapCount != fresh.MapCount) return true;
            return PointerSlotsDiffer(held.MapElements, fresh.MapElements, includeValue: true);
        }
        if (!string.IsNullOrEmpty(held.SetElemType))
        {
            if (Differ(held.SetDataAddr, fresh.SetDataAddr) || held.SetCount != fresh.SetCount) return true;
            return PointerSlotsDiffer(held.SetElements, fresh.SetElements, includeValue: false);
        }
        return false;
    }

    /// <summary>A map or set slot both readings hold whose key (or value) pointer now aims elsewhere.</summary>
    private static bool PointerSlotsDiffer(List<ContainerElementValue>? held, List<ContainerElementValue>? fresh,
                                           bool includeValue)
    {
        if (held == null || fresh == null) return false;
        var now = fresh.GroupBy(e => e.Index).ToDictionary(g => g.Key, g => g.First());
        return held.Any(e => now.TryGetValue(e.Index, out var f)
            && (ParseHexAddr(e.KeyPtrAddress) != ParseHexAddr(f.KeyPtrAddress)
                || (includeValue && ParseHexAddr(e.ValuePtrAddress) != ParseHexAddr(f.ValuePtrAddress))));
    }

    /// <summary>
    /// The elements an array container view shows, how many it ASKED for, and the count they belong to (<c>Total</c>,
    /// the element read's own when it read). A re-read of the view must show what opening it showed, and the parent
    /// walk's inline preview does not: it re-applies the Array Limit to a scalar view the slider does not govern.
    /// [WALK-REFRESH-SCALAR-SHRINK]
    /// </summary>
    /// <remarks>[A3-CONTAINER-4096-ADVICE] <c>Requested</c>: fewer back than asked means the DLL capped the reply
    /// (4,096 per request today), which the Array Limit slider cannot raise -- so the status must not send the user to
    /// it. Derived from the reply, never a hardcoded 4096. -1 means the bound that shortened the preview is unknown.
    /// </remarks>
    /// <param name="inlineIsCurrent">[R7-D-07] The inline preview was walked at the slider's CURRENT value. False for
    /// values from an earlier walk, made at whatever the slider said then.</param>
    private async Task<(List<ArrayElementValue> Elements, int Requested, int Total)> ReadArrayViewElementsAsync(
        LiveFieldValue field, string parentAddr, bool inlineIsCurrent, CancellationToken ct = default)
    {
        // All elements already inline (complete set)
        if (field.ArrayElements != null && field.ArrayElements.Count >= field.ArrayCount)
            return (field.ArrayElements, field.ArrayCount, field.ArrayCount);

        // [LW-EMPTIED-CONTAINER-REFRESH] The walk saw it empty, and the wire sends no elements for that: nothing to read.
        // A read would answer for whatever count it found a moment later, and read_array_elements refuses a struct inner
        // over 256 bytes outright.
        if (field.ArrayCount == 0)
            return (new List<ArrayElementValue>(), 0, 0);

        // Pointer/struct arrays: use the inline elements, which carry resolved names.
        // read_array_elements is scalar-only and cannot resolve pointer names.
        // [R7-D-07] Only a CURRENT preview was asked for at the slider's value. The last refresh's may have been
        // walked lower, and then a short reply is the old slider value, not the DLL's cap.
        // [R7-S10] ...or it IS the DLL's cap (a large array at a high slider): unknown, marked -1, names no lever.
        if (field.ArrayElements is { Count: > 0 } && IsPointerOrStructArrayType(field.ArrayInnerType))
            return (field.ArrayElements, inlineIsCurrent ? Math.Min(ArrayLimit, field.ArrayCount) : -1, field.ArrayCount);

        // Scalar arrays: fetch full element list from DLL
        if (!string.IsNullOrEmpty(field.ArrayInnerAddr) && !string.IsNullOrEmpty(parentAddr))
        {
            var result = await _dump.ReadArrayElementsAsync(
                parentAddr, field.Offset, field.ArrayInnerAddr,
                field.ArrayInnerType, field.ArrayElemSize, 0, field.ArrayCount, ct);
            // [WALK-REFRESH-SCALAR-SHRINK] The read counts the array again, and its elements belong to THAT count.
            // Against the walk's, an array that shrank in between would come back whole yet short, and read as a cap.
            // A cap is fewer back than both what was asked and what is there. One that grew was bounded by the walk's
            // own count, which no control governs: unknown (-1), and a re-read asks for the new count.
            var total = result.TotalCount;
            var requested = Math.Min(field.ArrayCount, total);
            if (result.Elements.Count >= requested && total > field.ArrayCount) requested = -1;
            return (result.Elements, requested, total);
        }

        return (field.ArrayElements ?? new(),
                inlineIsCurrent ? Math.Min(ArrayLimit, field.ArrayCount) : -1,   // [R7-D-07] [R7-S10]
                field.ArrayCount);
    }

    /// <summary>An array view's crumb label: the TRUE count, badged when fewer elements are shown.</summary>
    private static string ArrayViewLabel(LiveFieldValue field, int shown)
    {
        var typeLabel = !string.IsNullOrEmpty(field.ArrayStructType)
            ? field.ArrayStructType : field.ArrayInnerType;
        return $"{field.Name} [{field.ArrayCount} x {typeLabel}]"
            + ContainerTruncation.BadgeSuffix(shown, field.ArrayCount);
    }

    /// <summary>An array view's truncation status line ("" when complete); see
    /// <see cref="ReadArrayViewElementsAsync"/> for <paramref name="requested"/>.</summary>
    private static string ArrayViewStatus(int shown, int total, int requested)
        => requested < 0
            ? ContainerTruncation.UnknownBoundStatusLine(shown, total)                     // [R7-S10]
            : shown < requested
                ? ContainerTruncation.FixedCapStatusLine(shown, total, "elements")         // [A3-CONTAINER-4096-ADVICE]
                : ContainerTruncation.StatusLine(shown, total);

    private static string MapViewLabel(LiveFieldValue field)
    {
        var keyLabel = !string.IsNullOrEmpty(field.MapKeyType) ? field.MapKeyType : "?";
        var valLabel = !string.IsNullOrEmpty(field.MapValueType) ? field.MapValueType : "?";
        return $"{field.Name} {{Map: {field.MapCount}, {keyLabel} → {valLabel}}}"
            + ContainerTruncation.BadgeSuffix(field.MapElements?.Count ?? 0, field.MapCount);
    }

    private static string SetViewLabel(LiveFieldValue field)
    {
        var elemLabel = !string.IsNullOrEmpty(field.SetElemType) ? field.SetElemType : "?";
        return $"{field.Name} {{Set: {field.SetCount}, {elemLabel}}}"
            + ContainerTruncation.BadgeSuffix(field.SetElements?.Count ?? 0, field.SetCount);
    }

    private static string DataTableViewLabel(DataTableWalkResult dt)
        => $"RowMap [{dt.RowCount} x {dt.RowStructName}]" + ContainerTruncation.BadgeSuffix(dt.Rows.Count, dt.RowCount);

    /// <param name="inlineIsCurrent">[R7-D-07] The drill's re-read landed, so an inline preview was walked at the slider's
    /// CURRENT value. False when it fell back to the last refresh's values, walked at some earlier value.</param>
    private async Task NavigateToArrayContainerAsync(LiveFieldValue field, bool inlineIsCurrent = true)
    {
        // Fetch elements BEFORE adding breadcrumb — if the DLL call fails,
        // we must not leave a stale breadcrumb that causes repeated entries.
        var parentAddr = CurrentAddress;
        // ...and capture WHICH parent, at gesture time. parentAddr alone is not an
        // identity: a container drill pushes a crumb without changing CurrentAddress,
        // so an address-only check lets the very mislabel this guards against through.
        var parentAtGesture = CurrentCrumb;
        // The inline preview was walked at the slider's value (the drill re-reads the row first), so the slider is
        // what it asked for.
        var (elements, requested, total) = await ReadArrayViewElementsAsync(field, parentAddr, inlineIsCurrent);

        // Only add breadcrumb after successful element retrieval — and only if the
        // user is still where they launched this from. parentAddr was captured before
        // the await above, so BOTH the address and the offset can be stale.
        if (!IsStillOnParent(parentAtGesture))
        {
            StatusText = $"Navigation superseded — '{field.Name}' was discarded (you moved while it loaded).";
            _log.Info($"NAV✕Array {field.Name} discarded: parent changed during the element fetch");
            return;
        }

        // Scalar arrays are re-fetched in full above -- up to the DLL's per-request cap; pointer/struct arrays fall back
        // to the capped inline preview. Compare the elements actually shown against the true count.
        // [WALK-REFRESH-SCALAR-SHRINK] The field takes the count its elements were read at, so nothing that reads its
        // count can disagree with its rows.
        field.ArrayCount = total;
        var arrTruncStatus = ArrayViewStatus(elements.Count, field.ArrayCount, requested);
        if (arrTruncStatus.Length > 0) StatusText = arrTruncStatus;

        Breadcrumbs.Add(new BreadcrumbItem
        {
            Address = parentAddr,
            Label = ArrayViewLabel(field, elements.Count),
            FieldOffset = field.Offset,
            FieldName = field.Name,
            IsPointerDeref = false,
            IsContainerView = true,
            ContainerField = field,
            OwnerClassAddr = _currentClassAddr,
            OwnerClassName = FunctionsClassName,
            OwnerName = CurrentObjectName,   // still the owner's: the view is populated after this
        });
        _log.Info($"NAV→Container {field.Name} addr={parentAddr} off=0x{field.Offset:X} | BC={FormatBreadcrumbTrace()}");

        // Persist the displayed elements onto the cached field so a later Back-navigation
        // re-renders the SAME rows. GoBackAsync→RepopulateContainerView reads
        // ContainerField.ArrayElements; for a struct array whose inner struct reflects 0
        // fields the inline walk preview returns no elements, so the rows above were
        // fetched on-demand into the LOCAL `elements` list — without this assignment the
        // cached field stays empty and Back shows an EMPTY grid. No-op when `elements`
        // already is field.ArrayElements (the inline-complete branch).
        field.ArrayElements = elements;

        PopulateArrayContainerFields(elements, field);
    }

    private void NavigateToMapContainer(LiveFieldValue field)
    {
        var received = field.MapElements?.Count ?? 0;

        Breadcrumbs.Add(new BreadcrumbItem
        {
            Address = CurrentAddress,
            Label = MapViewLabel(field),
            FieldOffset = field.Offset,
            FieldName = field.Name,
            IsPointerDeref = false,
            IsContainerView = true,
            ContainerField = field,
            OwnerClassAddr = _currentClassAddr,
            OwnerClassName = FunctionsClassName,
            OwnerName = CurrentObjectName,   // still the owner's: the view is populated after this
        });
        _log.Info($"NAV→MapContainer {field.Name} addr={CurrentAddress} off=0x{field.Offset:X} | BC={FormatBreadcrumbTrace()}");

        var mapTruncStatus = ContainerTruncation.StatusLine(received, field.MapCount);
        if (mapTruncStatus.Length > 0) StatusText = mapTruncStatus;

        PopulateMapContainerFields(field.MapElements ?? new(), field);
    }

    private void NavigateToSetContainer(LiveFieldValue field)
    {
        var received = field.SetElements?.Count ?? 0;

        Breadcrumbs.Add(new BreadcrumbItem
        {
            Address = CurrentAddress,
            Label = SetViewLabel(field),
            FieldOffset = field.Offset,
            FieldName = field.Name,
            IsPointerDeref = false,
            IsContainerView = true,
            ContainerField = field,
            OwnerClassAddr = _currentClassAddr,
            OwnerClassName = FunctionsClassName,
            OwnerName = CurrentObjectName,   // still the owner's: the view is populated after this
        });
        _log.Info($"NAV→SetContainer {field.Name} addr={CurrentAddress} off=0x{field.Offset:X} | BC={FormatBreadcrumbTrace()}");

        var setTruncStatus = ContainerTruncation.StatusLine(received, field.SetCount);
        if (setTruncStatus.Length > 0) StatusText = setTruncStatus;

        PopulateSetContainerFields(field.SetElements ?? new(), field);
    }

    /// <summary>Preview text for the synthetic RowMap field injected into a DataTable's
    /// field grid. Pure so the truncation badge can be pinned without a dispatcher —
    /// <see cref="TryLoadDataTableRowsAsync"/>, its only caller, runs fire-and-forget and
    /// lands on the UI thread.</summary>
    internal static string DataTableFieldPreview(DataTableWalkResult dt) =>
        $"{{DataTable: {dt.RowCount} rows, {dt.RowStructName}}}"
        + ContainerTruncation.BadgeSuffix(dt.Rows.Count, dt.RowCount);

    /// <summary>internal for the DataTable drill test: the DataTable branch of
    /// NavigateToContainer is otherwise reachable only through a fire-and-forget
    /// dispatcher hop that populates <c>_cachedDataTableRows</c>.</summary>
    internal void NavigateToDataTableContainer(LiveFieldValue field, DataTableWalkResult dtResult)
    {
        // A container path of the [CONTAINERCAP] badge family. The grid holds only the
        // rows that fit WalkDataTableRowsAsync's fixed page (64), while RowCount is the
        // TRUE total the DLL reports. A crumb
        // printing RowCount alone would announce "5000" over the 64 rows of a 5,000-row
        // table, so a row that simply was not fetched would read as a row the table
        // does not contain.
        var received = dtResult.Rows.Count;

        Breadcrumbs.Add(new BreadcrumbItem
        {
            Address = CurrentAddress,
            Label = DataTableViewLabel(dtResult),
            FieldOffset = dtResult.RowMapOffset,
            FieldName = field.Name,
            IsPointerDeref = false,
            IsContainerView = true,
            IsDataTableView = true,
            ContainerField = field,
            DataTableData = dtResult,
            OwnerClassAddr = _currentClassAddr,
            OwnerClassName = FunctionsClassName,
            OwnerName = CurrentObjectName,   // still the owner's: the view is populated after this
        });
        _log.Info($"NAV\u2192DataTable {field.Name} addr={CurrentAddress} rows={received}/{dtResult.RowCount} struct={dtResult.RowStructName} | BC={FormatBreadcrumbTrace()}");

        // FixedCap wording, not StatusLine: the Array Limit slider does NOT govern this
        // view (WalkDataTableRowsAsync uses its own page size), so sending the user to
        // that slider would be a second false statement on top of the first.
        var dtTruncStatus = ContainerTruncation.FixedCapStatusLine(received, dtResult.RowCount, "rows");
        if (dtTruncStatus.Length > 0) StatusText = dtTruncStatus;

        PopulateDataTableRowFields(dtResult);
    }

    private void PopulateDataTableRowFields(DataTableWalkResult dtResult)
    {
        // Header carries the badge too — on CurrentObjectName, matching the Array / Map /
        // Set populate siblings — so a Back-navigation into this view (which re-enters
        // here without re-running NavigateToDataTableContainer) still says it.
        CurrentObjectName = "RowMap"
            + ContainerTruncation.BadgeSuffix(dtResult.Rows.Count, dtResult.RowCount);
        CurrentClassName = $"DataTable<{dtResult.RowStructName}>";
        HasData = true;
        ShowCeXml = false;
        HasParent = false;
        CurrentOuterAddr = "";
        CurrentOuterName = "";
        CurrentOuterClassName = "";
        ShowContainerOwner();

        Fields.Clear();
        _renderedCrumb = CurrentCrumb;   // [A4-NAV-BACKFIRST-GRAFT]
        _isDefinitionView = false;   // a container / row view, rendered without a walk [CEXML-DEFINITION-VIEW-AS-DATA]
        foreach (var row in dtResult.Rows)
        {
            // Build preview from first 2 scalar fields
            var preview = "";
            var previewParts = new List<string>();
            foreach (var fv in row.Fields)
            {
                if (previewParts.Count >= 2) break;
                if (!string.IsNullOrEmpty(fv.TypedValue) && fv.TypedValue != "0" && fv.TypedValue != "0.0"
                    && fv.TypeName != "ObjectProperty" && fv.TypeName != "ClassProperty")
                {
                    previewParts.Add($"{fv.Name}={fv.TypedValue}");
                }
                else if (!string.IsNullOrEmpty(fv.StrValue))
                {
                    var s = fv.StrValue.Length > 30 ? fv.StrValue[..30] + "..." : fv.StrValue;
                    previewParts.Add($"{fv.Name}=\"{s}\"");
                }
                else if (!string.IsNullOrEmpty(fv.PtrName))
                {
                    previewParts.Add($"{fv.Name}={fv.PtrName}");
                }
            }
            if (previewParts.Count > 0)
                preview = " | " + string.Join(", ", previewParts);

            // Actual byte offset of the uint8* pointer within TSparseArray data
            int rowPtrOffset = row.SparseIndex * dtResult.Stride + dtResult.FNameSize;
            var f = new LiveFieldValue
            {
                Name = $"[{row.SparseIndex}] {row.RowName}",
                TypeName = "StructProperty",
                Offset = rowPtrOffset,
                Size = 0,
                TypedValue = $"{{{dtResult.RowStructName}}}{preview}",
                // Enable struct navigation to drill into the row data
                StructDataAddr = row.DataAddr,
                StructClassAddr = dtResult.RowStructAddr,
                StructTypeName = dtResult.RowStructName,
            };
            if (!string.IsNullOrEmpty(row.DataAddr))
                f.FieldAddress = row.DataAddr;
            Fields.Add(f);
        }
    }

    private void PopulateArrayContainerFields(List<ArrayElementValue> elements, LiveFieldValue sourceField)
    {
        var typeLabel = !string.IsNullOrEmpty(sourceField.ArrayStructType)
            ? sourceField.ArrayStructType : sourceField.ArrayInnerType;
        CurrentObjectName = sourceField.Name
            + ContainerTruncation.BadgeSuffix(elements.Count, sourceField.ArrayCount);
        CurrentClassName = $"Array<{typeLabel}>";
        HasData = true;
        ShowCeXml = false;
        // Disable Parent button for container views (not a UObject)
        HasParent = false;
        CurrentOuterAddr = "";
        CurrentOuterName = "";
        CurrentOuterClassName = "";
        ShowContainerOwner();

        // Parse TArray::Data base address for computing element addresses
        ulong dataBase = 0;
        if (!string.IsNullOrEmpty(sourceField.ArrayDataAddr))
            ulong.TryParse(sourceField.ArrayDataAddr.Replace("0x", "").Replace("0X", ""),
                System.Globalization.NumberStyles.HexNumber, null, out dataBase);

        // Check if this is a struct array with navigation metadata
        bool isStructArray = sourceField.ArrayInnerType == "StructProperty"
            && !string.IsNullOrEmpty(sourceField.ArrayStructClassAddr);

        Fields.Clear();
        _renderedCrumb = CurrentCrumb;   // [A4-NAV-BACKFIRST-GRAFT]
        _isDefinitionView = false;   // a container / row view, rendered without a walk [CEXML-DEFINITION-VIEW-AS-DATA]
        foreach (var elem in elements)
        {
            // Compute element address for struct navigation
            var elemAddr = (isStructArray && dataBase != 0 && sourceField.ArrayElemSize > 0)
                ? $"0x{dataBase + (ulong)(elem.Index * sourceField.ArrayElemSize):X}" : "";

            var f = new LiveFieldValue
            {
                Name = $"[{elem.Index}]",
                TypeName = sourceField.ArrayInnerType,
                BoolNative = sourceField.ArrayInnerType == "BoolProperty",   // [A3-BOOL-NATIVE-NOWRITE] container bools are native
                Offset = elem.Index * sourceField.ArrayElemSize,
                Size = sourceField.ArrayElemSize,
                HexValue = elem.Hex,
                TypedValue = !string.IsNullOrEmpty(elem.PtrName)
                    ? (!string.IsNullOrEmpty(elem.PtrClassName)
                        ? $"{elem.PtrName} ({elem.PtrClassName})"
                        : elem.PtrName)
                    : (!string.IsNullOrEmpty(elem.EnumName) ? elem.EnumName : elem.Value),
                PtrAddress = elem.PtrAddress,
                PtrName = elem.PtrName,
                PtrClassName = elem.PtrClassName,
                EnumName = elem.EnumName,
                // The array property holds the names for all of them [AOBM-PLUSCE-DROPDOWN]
                EnumAddr = sourceField.ArrayEnumAddr,
                EnumEntries = sourceField.ArrayEnumEntries,
                // Struct navigation for StructProperty elements
                StructDataAddr = elemAddr,
                StructClassAddr = isStructArray ? sourceField.ArrayStructClassAddr : "",
                StructTypeName = isStructArray ? sourceField.ArrayStructType : "",
            };
            if (dataBase != 0 && sourceField.ArrayElemSize > 0)
                f.FieldAddress = $"0x{dataBase + (ulong)(elem.Index * sourceField.ArrayElemSize):X}";
            Fields.Add(f);
        }
        ApplyPendingElementScroll();
    }

    // internal (not private) so a test can drive the real seam: this method's element geometry
    // is invisible to a test that exercises the helpers in isolation.
    internal void PopulateMapContainerFields(List<ContainerElementValue> elements, LiveFieldValue sourceField)
    {
        var keyLabel = !string.IsNullOrEmpty(sourceField.MapKeyType) ? sourceField.MapKeyType : "?";
        var valLabel = !string.IsNullOrEmpty(sourceField.MapValueType) ? sourceField.MapValueType : "?";
        CurrentObjectName = sourceField.Name
            + ContainerTruncation.BadgeSuffix(elements.Count, sourceField.MapCount);
        CurrentClassName = $"Map<{keyLabel}, {valLabel}>";
        HasData = true;
        ShowCeXml = false;
        HasParent = false;
        CurrentOuterAddr = "";
        CurrentOuterName = "";
        CurrentOuterClassName = "";
        ShowContainerOwner();

        // Parse TSparseArray::Data base address for computing element addresses
        ulong dataBase = 0;
        if (!string.IsNullOrEmpty(sourceField.MapDataAddr))
            ulong.TryParse(sourceField.MapDataAddr.Replace("0x", "").Replace("0X", ""),
                System.Globalization.NumberStyles.HexNumber, null, out dataBase);
        // Geometry comes from the DLL (it is the only side that knows alignof(Key)/alignof(Value)),
        // never from a client-side re-derivation — see ContainerGeometry.
        int valOffset = ContainerGeometry.MapValueOffsetOf(sourceField);
        int stride = ContainerGeometry.MapStrideOf(sourceField);

        // Check if value type is StructProperty with navigation metadata
        bool isStructValue = sourceField.MapValueType == "StructProperty"
            && !string.IsNullOrEmpty(sourceField.MapValueStructAddr);

        Fields.Clear();
        _renderedCrumb = CurrentCrumb;   // [A4-NAV-BACKFIRST-GRAFT]
        _isDefinitionView = false;   // a container / row view, rendered without a walk [CEXML-DEFINITION-VIEW-AS-DATA]
        if (elements.Count == 0 && sourceField.MapCount > 0)   // an emptied map is complete, not unreadable
        {
            // Show metadata summary when element data couldn't be read
            StatusText = $"Map has {sourceField.MapCount} entries but element data could not be read (key={keyLabel} sz={sourceField.MapKeySize}, val={valLabel} sz={sourceField.MapValueSize})";
        }
        foreach (var elem in elements)
        {
            var keyDisplay = !string.IsNullOrEmpty(elem.KeyPtrName) ? elem.KeyPtrName : elem.Key;
            var valDisplay = !string.IsNullOrEmpty(elem.ValuePtrName) ? elem.ValuePtrName : elem.Value;

            // Value's absolute address: entry start + aligned value offset.
            ulong valAddr = ContainerGeometry.MapValueAddress(sourceField, dataBase, elem.Index);
            var valStructAddr = (isStructValue && valAddr != 0) ? $"0x{valAddr:X}" : "";

            var f = new LiveFieldValue
            {
                Name = $"[{elem.Index}] {keyDisplay}",
                TypeName = sourceField.MapValueType,
                BoolNative = sourceField.MapValueType == "BoolProperty",     // [A3-BOOL-NATIVE-NOWRITE]
                Offset = elem.Index * stride,
                // The row DESCRIBES THE VALUE: TypeName is the value's type and FieldAddress below
                // is the value's address, so Size must be the value's size too. It reaches
                // FieldValueConverter.TryConvert as the write length: the whole pair's size —
                // 8 for a TMap<int32, enum4> — would write 8 bytes over a 4-byte value,
                // clobbering the next element's key.
                Size = sourceField.MapValueSize,
                HexValue = !string.IsNullOrEmpty(elem.ValueHex) ? $"{elem.KeyHex} | {elem.ValueHex}" : elem.KeyHex,
                TypedValue = $"{keyDisplay} \u2192 {valDisplay}",
                // Enable → navigation for ObjectProperty values
                PtrAddress = elem.ValuePtrAddress,
                PtrName = elem.ValuePtrName,
                PtrClassName = elem.ValuePtrClassName,
                // Struct navigation for StructProperty values
                StructDataAddr = valStructAddr,
                StructClassAddr = isStructValue ? sourceField.MapValueStructAddr : "",
                StructTypeName = isStructValue ? sourceField.MapValueStructType : "",
            };
            // FieldAddress is the VALUE's address, not the element base.
            //
            // A TPair stores the key FIRST, so the element base IS the key. Every consumer of
            // FieldAddress on this row treats it as the row's TypeName — which is MapValueType:
            // the inline editor writes there (CommitFieldEditAsync), "+CE" pushes it as a record
            // typed from the value, the Hex button navigates there, and the Address column shows
            // it. Publishing the element base would aim all four at the key, so an inline edit of
            // a TMap<FName,int32> value would write the user's 4 bytes over the FName key —
            // silently corrupting the map in a live game.
            //
            // Offset deliberately stays the ELEMENT BASE offset: MapValueDrillOffset() adds
            // valOffset back when a drill-down builds a breadcrumb, so adding it here as well
            // would double-count it in every CE/CSX pointer chain.
            if (valAddr != 0)
                f.FieldAddress = $"0x{valAddr:X}";
            Fields.Add(f);
        }
        ApplyPendingElementScroll();
    }

    /// <summary>
    /// [LW-BACK-CONTAINER-HEADER-ADDR] A container view stands for the object that owns the container: the header's
    /// address and the Functions list are that owner's, as on the drill that opened the view. Every other render of the
    /// view skips the walk that would set them, which would leave them on whatever object was walked last -- the
    /// header's Addr chip would copy the element just left, and the Functions list would offer that object's functions
    /// under the owner's view. So each container render puts the owner back from its crumb.
    /// </summary>
    private void ShowContainerOwner()
    {
        if (CurrentCrumb is not { IsContainerView: true } crumb) return;
        if (!string.IsNullOrEmpty(crumb.Address)) CurrentAddress = crumb.Address;
        ShowFunctionsOf(crumb.OwnerClassAddr, crumb.OwnerClassName);
    }

    /// <summary>
    /// Re-populate the container view from a (potentially refreshed) container field.
    /// Dispatches to the appropriate populate helper based on container type.
    /// </summary>
    private void RepopulateContainerView(LiveFieldValue containerField, BreadcrumbItem? bc = null)
    {
        // [LW-EMPTIED-CONTAINER-REFRESH] A count of -1 is "not this kind"; 0 is a container emptied since the drill,
        // still its kind. Keyed on a count above zero, an emptied one matched nothing and its old rows stayed on screen.
        // DataTable rows: use cached DataTableWalkResult from breadcrumb
        if (bc is { IsDataTableView: true, DataTableData: not null })
        {
            PopulateDataTableRowFields(bc.DataTableData);
        }
        else if (containerField.ArrayCount >= 0 && !string.IsNullOrEmpty(containerField.ArrayInnerType))
        {
            PopulateArrayContainerFields(containerField.ArrayElements ?? new(), containerField);
        }
        else if (containerField.MapCount >= 0 && !string.IsNullOrEmpty(containerField.MapKeyType))
        {
            PopulateMapContainerFields(containerField.MapElements ?? new(), containerField);
        }
        else if (containerField.SetCount >= 0 && !string.IsNullOrEmpty(containerField.SetElemType))
        {
            PopulateSetContainerFields(containerField.SetElements ?? new(), containerField);
        }
    }

    /// <summary>
    /// Re-populate a path-synthetic container crumb on Back-navigation.
    ///
    /// <see cref="PathStepToBreadcrumbs"/> emits the array-field level of a
    /// Locate-in-GWorld object-pointer-array hop as a container crumb whose
    /// <see cref="BreadcrumbItem.ContainerField"/> is deliberately left null — the
    /// GWorld path step carries no TArray::Data base / element count / resolved
    /// element list, so the view cannot be rebuilt from the crumb alone. The normal
    /// container re-populate branch is gated on ContainerField != null, so without
    /// this such a crumb would fall through to a plain parent re-walk and render the
    /// PARENT object's field grid instead of the array element view (a silent
    /// mis-render — the crumb label says e.g. "SpawnedAttributes" but the grid shows
    /// the owning object). Here we lazily hydrate it: re-walk the parent object live
    /// (the crumb's Address is the parent), match the container field by name +
    /// offset (the same lookup <see cref="RefreshAsync"/> uses), and re-populate the
    /// container element view from the freshly-resolved field. Returns true if it
    /// handled the crumb; false (no live match / not a container) lets the caller
    /// fall through to the existing re-walk.
    /// </summary>
    private async Task<bool> TryRepopulateSyntheticContainerAsync(BreadcrumbItem item)
    {
        if (!item.IsContainerView || item.ContainerField != null) return false;

        // [LEAD-BOOKMARK-DT-ROWVIEW-NOT-LAST] A DataTable row view without rows is one whose table a bookmark load
        // refused (gone, or not the table the rows were drilled from). No reflected field holds a table's rows, so there
        // is nothing to re-hydrate: the caller walks the address, and this line says why that is not the row view.
        if (item.IsDataTableView)
        {
            StatusText = DataTableNotRestoredText;
            return false;
        }

        // [LEAD-LW-SYNTH-CONTAINER-STRUCT-OWNER] The owner is walked with its own crumb's class, as Refresh walks it. A
        // container crumb carries none, and an inline-struct owner walked without its UScriptStruct is read as a
        // UObject: the field is not found and the view falls through to a plain walk of that address.
        var ownerAt = Breadcrumbs.IndexOf(item);
        var ownerCrumb = ownerAt > 0 ? Breadcrumbs[ownerAt - 1] : null;
        var classAddr = ownerCrumb != null && !string.IsNullOrEmpty(ownerCrumb.ClassAddr)
                        && ParseHexAddr(ownerCrumb.Address) == ParseHexAddr(item.Address)
            ? ownerCrumb.ClassAddr
            : string.IsNullOrEmpty(item.ClassAddr) ? null : item.ClassAddr;
        var result = await _dump.WalkInstanceAsync(item.Address, classAddr, arrayLimit: ArrayLimit, previewLimit: PreviewLimit, fillGaps: FillGaps);
        result = await AutoFillGapsRetryAsync(result, item.Address, classAddr);
        // [A4-NAV-BACKFIRST-GRAFT] The spine moved during this walk; the caller's own
        // render is then discarded by its RenderSuperseded check.
        if (!ReferenceEquals(CurrentCrumb, item)) return false;

        var field = FixedArrays.WithElements(result.Fields)
            .FirstOrDefault(f => f.Name == item.FieldName && f.Offset == item.FieldOffset);
        if (field == null) return false;

        // Only handle when the matched field resolves to a container; otherwise let the caller fall through to a
        // normal re-walk. [LW-SYNTH-EMPTIED-BACK] Kinds as RepopulateContainerView keys them: one emptied since the
        // path was found is a count of 0, still its kind, and shows empty -- not as the parent's grid.
        bool willRepopulate =
            (field.ArrayCount >= 0 && !string.IsNullOrEmpty(field.ArrayInnerType)) ||
            (field.MapCount >= 0 && !string.IsNullOrEmpty(field.MapKeyType)) ||
            (field.SetCount >= 0 && !string.IsNullOrEmpty(field.SetElemType));
        if (!willRepopulate) return false;

        // [LW-BACK-CONTAINER-HEADER-ADDR] The owner was just walked, and the path that built this crumb never knew its class.
        if (!string.IsNullOrEmpty(result.ClassAddr))
        {
            item.OwnerClassAddr = result.ClassAddr;
            item.OwnerClassName = result.ClassName;
            var at = Breadcrumbs.IndexOf(item);
            item.OwnerName = OwnerViewName(at > 0 ? Breadcrumbs[at - 1] : null, result.Name);
        }
        RepopulateContainerView(field, item);
        _log.Info($"NAV⇒SyntheticContainer rehydrated {item.FieldName} @ {item.Address} off={FormatCrumbOffset(item.FieldOffset)}");
        return true;
    }

    private void PopulateSetContainerFields(List<ContainerElementValue> elements, LiveFieldValue sourceField)
    {
        var elemLabel = !string.IsNullOrEmpty(sourceField.SetElemType) ? sourceField.SetElemType : "?";
        CurrentObjectName = sourceField.Name
            + ContainerTruncation.BadgeSuffix(elements.Count, sourceField.SetCount);
        CurrentClassName = $"Set<{elemLabel}>";
        HasData = true;
        ShowCeXml = false;
        HasParent = false;
        CurrentOuterAddr = "";
        CurrentOuterName = "";
        CurrentOuterClassName = "";
        ShowContainerOwner();

        // Parse TSparseArray::Data base address for computing element addresses
        ulong dataBase = 0;
        if (!string.IsNullOrEmpty(sourceField.SetDataAddr))
            ulong.TryParse(sourceField.SetDataAddr.Replace("0x", "").Replace("0X", ""),
                System.Globalization.NumberStyles.HexNumber, null, out dataBase);
        int stride = ContainerGeometry.SetStrideOf(sourceField);

        // Check if element type is StructProperty with navigation metadata
        bool isStructElem = sourceField.SetElemType == "StructProperty"
            && !string.IsNullOrEmpty(sourceField.SetElemStructAddr);

        Fields.Clear();
        _renderedCrumb = CurrentCrumb;   // [A4-NAV-BACKFIRST-GRAFT]
        _isDefinitionView = false;   // a container / row view, rendered without a walk [CEXML-DEFINITION-VIEW-AS-DATA]
        foreach (var elem in elements)
        {
            var display = !string.IsNullOrEmpty(elem.KeyPtrName) ? elem.KeyPtrName : elem.Key;

            // Compute struct element address
            var structAddr = (isStructElem && dataBase != 0 && stride > 0)
                ? $"0x{dataBase + (ulong)(elem.Index * stride):X}" : "";

            var f = new LiveFieldValue
            {
                Name = $"[{elem.Index}]",
                TypeName = sourceField.SetElemType,
                BoolNative = sourceField.SetElemType == "BoolProperty",      // [A3-BOOL-NATIVE-NOWRITE]
                Offset = elem.Index * stride,
                Size = sourceField.SetElemSize,
                HexValue = elem.KeyHex,
                TypedValue = display,
                // Enable → navigation for ObjectProperty elements
                PtrAddress = elem.KeyPtrAddress,
                PtrName = elem.KeyPtrName,
                PtrClassName = elem.KeyPtrClassName,
                // Struct navigation for StructProperty elements
                StructDataAddr = structAddr,
                StructClassAddr = isStructElem ? sourceField.SetElemStructAddr : "",
                StructTypeName = isStructElem ? sourceField.SetElemStructType : "",
            };
            if (dataBase != 0 && stride > 0)
                f.FieldAddress = $"0x{dataBase + (ulong)(elem.Index * stride):X}";
            Fields.Add(f);
        }
        ApplyPendingElementScroll();
    }

    /// <summary>
    /// Apply a pending "[N]" scroll hint left over after Open-from-Find-Refs's
    /// auto-drill chain. The first scroll hint (container field name) was
    /// consumed by UpdateDisplay; UpdateDisplay re-armed
    /// _pendingScrollFieldName with "[N]" before triggering NavigateToContainer
    /// so the freshly-built container Fields list scrolls to the matching
    /// element entry. Map elements use the "[N] keyDisplay" naming pattern, so
    /// we accept either an exact match or a "[N] " prefix.
    /// </summary>
    private void ApplyPendingElementScroll()
    {
        if (string.IsNullOrEmpty(_pendingScrollFieldName)) return;
        var hint = _pendingScrollFieldName;
        // Only intercept "[N]" element hints here — non-bracket hints belong
        // to the UpdateDisplay scroll path (object-instance fields).
        if (hint.Length < 3 || hint[0] != '[' || !hint.EndsWith("]")) return;

        _pendingScrollFieldName = null;
        var hit = Fields.FirstOrDefault(f =>
            f.Name == hint || f.Name.StartsWith(hint + " ", StringComparison.Ordinal));
        if (hit != null)
        {
            SelectedField = hit;
            ScrollToFieldRequested?.Invoke(hit.Name);
            _log.Info($"PopulateContainer: auto-scrolled to '{hit.Name}' (element hint '{hint}')");
        }
        else
        {
            _log.Info($"PopulateContainer: element hint '{hint}' not found");
        }
    }

    /// <summary>
    /// Post-match container drill shared by the by-name (Find Refs) and
    /// by-offset (Value Search) scroll paths in UpdateDisplay. When an
    /// element index is pending and the matched field is a navigable
    /// container, drill in and leave a "[N]" hint so the freshly-built
    /// element view scrolls to the matched entry. No-op for direct fields
    /// (pending index &lt; 0) or non-container matches.
    /// </summary>
    private void TryDrillIntoMatchedContainer(LiveFieldValue hit)
    {
        if (_pendingDrillElementIndex < 0) return;
        var elemIndex = _pendingDrillElementIndex;
        _pendingDrillElementIndex = -1;
        if (hit.IsContainerNavigable)
        {
            // Stage the element scroll hint so PopulateContainerFields
            // (called by NavigateToContainerAsync) picks it up.
            _pendingScrollFieldName = $"[{elemIndex}]";
            _log.Info($"UpdateDisplay: auto-drill into container '{hit.Name}' element [{elemIndex}]");
            // No re-read: this row comes from the walk UpdateDisplay is applying right now, so a
            // second walk would only repeat it. And it would cost the ORDERING: this call is not
            // awaited, so a pipe round trip here lets the caller's "Opened … · ← Back returns to"
            // line land first and the drill's truncation notice overwrite it — and that hint is the
            // only way back out of a re-rooted spine. [P4-CONTAINER-BASE]
            _ = DrillContainerAsync(hit, rereadFirst: false);
        }
        else
        {
            _log.Info($"UpdateDisplay: skipped auto-drill — '{hit.Name}' is not container-navigable");
        }
    }

    /// <summary>
    /// Create a container field copy retaining only the elements matching the
    /// selected synthetic fields (one or more). Extracts sparse indices from
    /// each selected field's "[N]" or "[N] description" name pattern.
    /// Used by Copy CE Field(s) export to emit one container with N filtered
    /// elements instead of N separate top-level entries — preserves CE's
    /// hierarchical structure (container header + nested elements under same
    /// pointer chain).
    /// If no selected field has a parseable sparse index, returns the whole
    /// container (the single-select fallback).
    /// </summary>
    internal static LiveFieldValue FilterContainerToElement(
        LiveFieldValue containerField, IReadOnlyList<LiveFieldValue> selectedFields)
    {
        var indices = new HashSet<int>();
        foreach (var f in selectedFields)
        {
            var idx = ParseSparseIndex(f.Name);
            if (idx.HasValue) indices.Add(idx.Value);
        }
        if (indices.Count == 0) return containerField;

        if (containerField.DataTableRowCount > 0 && containerField.DataTableRowData != null)
        {
            return new LiveFieldValue
            {
                Name = containerField.Name,
                TypeName = containerField.TypeName,
                Offset = containerField.Offset,
                Size = containerField.Size,
                DataTableRowCount = containerField.DataTableRowCount,
                DataTableStructName = containerField.DataTableStructName,
                DataTableFNameSize = containerField.DataTableFNameSize,
                DataTableStride = containerField.DataTableStride,
                DataTableRowStructAddr = containerField.DataTableRowStructAddr,
                DataTableRowData = containerField.DataTableRowData
                    .Where(r => indices.Contains(r.SparseIndex)).ToList(),
            };
        }

        if (containerField.MapCount > 0 && containerField.MapElements != null)
        {
            return new LiveFieldValue
            {
                Name = containerField.Name,
                TypeName = containerField.TypeName,
                Offset = containerField.Offset,
                Size = containerField.Size,
                MapCount = containerField.MapCount,
                MapKeyType = containerField.MapKeyType,
                MapValueType = containerField.MapValueType,
                MapKeySize = containerField.MapKeySize,
                MapValueSize = containerField.MapValueSize,
                // Geometry MUST survive the filter or the emitters silently fall back to a
                // guess, and exporting SELECTED map elements would lay out differently from
                // exporting the same map whole. The sibling clone in CeXmlExportService keeps
                // it too.
                MapValueOffset = containerField.MapValueOffset,
                MapStride = containerField.MapStride,
                MapDataAddr = containerField.MapDataAddr,
                MapKeyStructAddr = containerField.MapKeyStructAddr,
                MapKeyStructType = containerField.MapKeyStructType,
                MapValueStructAddr = containerField.MapValueStructAddr,
                MapValueStructType = containerField.MapValueStructType,
                MapElements = containerField.MapElements.Where(e => indices.Contains(e.Index)).ToList(),
            };
        }

        if (containerField.SetCount > 0 && containerField.SetElements != null)
        {
            return new LiveFieldValue
            {
                Name = containerField.Name,
                TypeName = containerField.TypeName,
                Offset = containerField.Offset,
                Size = containerField.Size,
                SetCount = containerField.SetCount,
                SetElemType = containerField.SetElemType,
                SetElemSize = containerField.SetElemSize,
                SetStride = containerField.SetStride,
                SetDataAddr = containerField.SetDataAddr,
                SetElemStructAddr = containerField.SetElemStructAddr,
                SetElemStructType = containerField.SetElemStructType,
                SetElements = containerField.SetElements.Where(e => indices.Contains(e.Index)).ToList(),
            };
        }

        if (containerField.ArrayCount > 0 && containerField.ArrayElements != null)
        {
            return new LiveFieldValue
            {
                Name = containerField.Name,
                TypeName = containerField.TypeName,
                Offset = containerField.Offset,
                Size = containerField.Size,
                ArrayCount = containerField.ArrayCount,
                ArrayInnerType = containerField.ArrayInnerType,
                ArrayStructType = containerField.ArrayStructType,
                ArrayElemSize = containerField.ArrayElemSize,
                ArrayInnerAddr = containerField.ArrayInnerAddr,
                ArrayDataAddr = containerField.ArrayDataAddr,
                ArrayStructClassAddr = containerField.ArrayStructClassAddr,
                SoftArrayFNameSize = containerField.SoftArrayFNameSize,
                SoftArrayIsTopLevelAssetPath = containerField.SoftArrayIsTopLevelAssetPath,
                SoftArrayPathOffset = containerField.SoftArrayPathOffset,
                DelegatePad = containerField.DelegatePad,
                ArrayElemDelegatePad = containerField.ArrayElemDelegatePad,   // [A4-DELEGATE-ARRAY-PAD]
                ArrayElements = containerField.ArrayElements.Where(e => indices.Contains(e.Index)).ToList(),
                ArrayEnumAddr = containerField.ArrayEnumAddr,
                ArrayEnumEntries = containerField.ArrayEnumEntries,
            };
        }

        return containerField; // fallback: emit whole container
    }

    /// <summary>Parse sparse index from "[N]" or "[N] name" patterns.</summary>
    private static int? ParseSparseIndex(string name)
    {
        if (string.IsNullOrEmpty(name) || name[0] != '[') return null;
        var endBracket = name.IndexOf(']');
        if (endBracket <= 1) return null;
        if (int.TryParse(name.Substring(1, endBracket - 1), out var index))
            return index;
        return null;
    }

    /// <summary>
    /// Check if an array inner type needs its elements resolved (pointer names, struct fields).
    /// read_array_elements only handles scalars; pointer/struct arrays must use
    /// the inline elements from walk_instance which have full resolution.
    /// </summary>
    private static bool IsPointerOrStructArrayType(string innerType)
        => innerType is "ObjectProperty" or "ClassProperty"
            or "WeakObjectProperty"
            or "SoftObjectProperty" or "SoftClassProperty"
            // [UE4-ASSETPTR-EXPORTS] 4.11-4.17's soft pointers: the walk's elements carry each asset path
            or "AssetObjectProperty" or "AssetClassProperty"
            or "LazyObjectProperty"
            or "InterfaceProperty"
            or "DelegateProperty"
            or "MulticastDelegateProperty" or "MulticastInlineDelegateProperty"
            or "StructProperty";

    /// <summary>
    /// Record a spine re-root in the log. The user-facing note goes to
    /// <see cref="StatusText"/> only, which reaches no log and is gone the moment the
    /// next status replaces it — so without this line the logs show the re-anchor solely as a
    /// <c>bcCount</c> SMALLER than the crumb count in the same line's <c>BC=</c> trace.
    /// That is a genuine witness, but it reads as a contradiction, and it is
    /// indistinguishable from an export rooted somewhere that legitimately has one crumb
    /// (a GameEngine root). Say it outright instead. No-op when nothing was dropped.
    /// </summary>
    private void LogReanchor(IReadOnlyList<BreadcrumbItem> before, IReadOnlyList<BreadcrumbItem> after)
    {
        if (after.Count >= before.Count) return;
        if (after.Count > 0 && after[0].IsHandleHop)
        {
            _log.Info($"CEXML re-anchored: dropped {before.Count - after.Count} hop(s) above the handle hop "
                    + $"'{after[0].FieldName}' (a weak pointer or delegate binding holds an object index, not an "
                    + $"address); root is now {after[0].Label} @ {after[0].Address} (absolute, session-only)");
            return;
        }
        var root = after.Count > 0 ? (after[0].FieldName ?? after[0].Label) : "(none)";
        _log.Info($"CEXML re-anchored: dropped {before.Count - after.Count} offset-less hop(s); "
                + $"root is now {root} @ {(after.Count > 0 ? after[0].Address : "")} "
                + "(absolute, session-only — no pointer chain from GWorld exists)");
    }

    /// <summary>
    /// Render a breadcrumb / field offset for a LOG line. A negative value is the
    /// "this hop has no offset" sentinel (a GWorld actor-list entry, a World-Partition
    /// recovery hop), and `0x{-1:X}` prints it as <c>0xFFFFFFFF</c> — which is both
    /// meaningless as an offset and confusable with the very defect the sentinel exists
    /// to prevent (`+FFFFFFFF` in an emitted CE table). Logs are this project's primary
    /// evidence channel, so print what it MEANS.
    /// </summary>
    internal static string FormatCrumbOffset(int offset)
        => offset < 0 ? "none" : $"0x{offset:X}";

    /// <summary>
    /// One-line note for a CE export whose spine was re-rooted by
    /// <see cref="CeXmlExportService.AnchorAtLastUnchainableHop"/>. Empty when nothing
    /// was dropped, so the normal export line is unchanged.
    ///
    /// <para>The user asked for a chain from GWorld and is getting one from an absolute
    /// address instead — that is a real downgrade (it dies on the next restart) and
    /// saying so is the difference between a session-only table and a table the user
    /// thinks is restart-stable. The alternative is a chain that is simply WRONG: the dropped
    /// hop has no offset, so a chain through it walks <c>[UWorld + 0]</c> into the world's
    /// vtable pointer.</para>
    /// </summary>
    internal static string ReanchorNote(
        IReadOnlyList<BreadcrumbItem> before, IReadOnlyList<BreadcrumbItem> after)
    {
        if (after.Count >= before.Count) return "";
        var root = after.Count > 0 ? after[0] : null;
        var name = root == null ? "the object"
                 : !string.IsNullOrEmpty(root.Label) ? root.Label
                 : root.FieldName;
        if (root is { IsHandleHop: true })
            return " " + Res.Format("str.LiveWalker.CeReanchoredAtHandle", name, root.FieldName);
        return $" ⚠ Chain re-rooted at {name} (absolute address, session-only): "
             + "it is reached through its Outer, not through a field of the world, "
             + "so no pointer chain from GWorld exists.";
    }

    /// <summary>[LEAD-DT-EXPORT-64ROWS] How many elements or rows of a container were read into it: what a selection is
    /// measured against.</summary>
    internal static int LoadedElementCount(LiveFieldValue f)
        => f.DataTableRowData?.Count ?? f.ArrayElements?.Count ?? f.MapElements?.Count ?? f.SetElements?.Count ?? 0;

    /// <param name="elementsChosen">The fields are a container cut down to the elements the user selected
    /// (<see cref="FilterContainerToElement"/>): fewer than the total by choice, so that container is not reported
    /// as cut.</param>
    /// <param name="nested">[CEXPORT-NESTED-TRUNC-NOTE] The fields of the structs and pointer targets the export walked
    /// below <paramref name="fields"/>, whose containers the same Array Limit cut.</param>
    internal static string? BuildContainerLimitWarning(IEnumerable<LiveFieldValue> fields, int arrayLimit,
                                                       bool elementsChosen = false,
                                                       IEnumerable<LiveFieldValue>? nested = null)
    {
        // Each entry is held open -- "Name (Kind: …" -- so the nested ones can be closed with how often they were met.
        var truncated = new List<string>();
        var tablesCut = new List<string>();
        var nestedTruncated = new List<string>();
        var nestedTablesCut = new List<string>();
        void Scan(LiveFieldValue f, List<string> cut, List<string> tables)
        {
            // The array's own row says it for the rows given; below them its first value does (see FixedArrayCut).
            var first = f.FixedElements?.FirstOrDefault() ?? (ReferenceEquals(cut, nestedTruncated) ? f : null);
            if (first?.FixedArrayCut is { } c) cut.Add($"{c.Name} (Fixed array: {c.Total} total, {c.Loaded} loaded");
            foreach (var value in f.FixedElements ?? new()) Scan(value, cut, tables);
            // [LEAD-DT-EXPORT-64ROWS] A table exports the rows its RowMap field carries: one fixed page of
            // WalkDataTableRowsAsync, not the Array Limit, so it is said apart from the slider's containers.
            if (f.DataTableRowData is { } rows && f.DataTableRowCount > rows.Count)
                tables.Add(TableCutEntryText(f.Name, f.DataTableRowCount, rows.Count));
            // Every row cuts the same columns.
            foreach (var column in (f.DataTableRowData ?? new()).SelectMany(r => r.Fields).Select(v => v.FixedArrayCut).OfType<(string Name, int Loaded, int Total)>().Distinct())
                cut.Add($"{f.Name}.{column.Name} (Fixed array: {column.Total} total, {column.Loaded} loaded");
            if (f.ArrayCount > arrayLimit)
                cut.Add($"{f.Name} (Array: {f.ArrayCount} total, {f.ArrayElements?.Count ?? 0} loaded");
            if (f.MapCount > arrayLimit)
                cut.Add($"{f.Name} (Map: {f.MapCount} total, {f.MapElements?.Count ?? 0} loaded");
            if (f.SetCount > arrayLimit)
                cut.Add($"{f.Name} (Set: {f.SetCount} total, {f.SetElements?.Count ?? 0} loaded");
        }
        if (!elementsChosen)
        {
            var rows = fields.ToList();
            // The values of an opened array are rows beside it, and Scan reaches them through it.
            var ofArrays = rows.SelectMany(f => f.FixedElements ?? new()).Select(e => (e.Name, e.Offset)).ToHashSet();
            foreach (var f in rows)
                if (!f.IsFixedElement || !ofArrays.Contains((f.Name, f.Offset))) Scan(f, truncated, tablesCut);
        }
        foreach (var f in nested ?? Enumerable.Empty<LiveFieldValue>()) Scan(f, nestedTruncated, nestedTablesCut);
        truncated = truncated.Select(e => e + ")").Concat(NestedEntries(nestedTruncated)).ToList();
        tablesCut = tablesCut.Select(e => e + ")").Concat(NestedEntries(nestedTablesCut)).ToList();
        var parts = new List<string>();
        if (truncated.Count > 0)
            parts.Add($"⚠ Container element limit ({arrayLimit}): {string.Join(", ", truncated)}");
        if (tablesCut.Count > 0)
            parts.Add(TablePageCutText(string.Join(", ", tablesCut)));
        return parts.Count == 0 ? null : string.Join(" ", parts);
    }

    /// <summary>[CEXPORT-NESTED-TRUNC-NOTE] The resolver walks each element of a struct array apart, so one
    /// cut is met once per walked object. Each is said once with that count, and past a few the rest are counted.</summary>
    private static IEnumerable<string> NestedEntries(List<string> open)
    {
        const int shown = 5;
        var grouped = open.GroupBy(e => e).Select(g => g.Count() > 1
            ? NestedManyText(g.Key, g.Count())
            : NestedOnceText(g.Key)).ToList();
        foreach (var e in grouped.Take(shown)) yield return e;
        if (grouped.Count > shown) yield return NestedMoreText(grouped.Count - shown);
    }

    [RelayCommand]
    private async Task NavigateToBreadcrumbAsync(BreadcrumbItem? item)
    {
        if (item == null) return;

        // Jumping to a breadcrumb shows different data — drop the field filter.
        ClearFieldSearchForNavigation();

        // Snapshot the level being left while the grid still shows it, so Forward
        // (and a later Back into it) can restore selection + scroll. Harmless when
        // the jump turns out to be a no-op (clicking the deepest crumb).
        CaptureCrumbViewState();

        try
        {
            ClearStatus();
            IsLoading = true;

            // Remove all breadcrumbs after this one
            var idx = Breadcrumbs.IndexOf(item);
            if (idx < 0) return;

            var removedCount = Breadcrumbs.Count - idx - 1;
            // A breadcrumb jump is N Backs, so the truncated crumbs go onto the
            // forward history deepest-LAST — that puts the nearest one on top, and
            // repeated Forward walks back down the way we came.
            BreadcrumbItem? cameBackFrom = null;   // ends as the target's child: the row drilled through
            while (Breadcrumbs.Count > idx + 1)
            {
                var dropped = Breadcrumbs[^1];
                Breadcrumbs.RemoveAt(Breadcrumbs.Count - 1);
                PushForward(dropped);
                cameBackFrom = dropped;
            }

            _log.Info($"NAV⇒BC[{idx}] {item.FieldName ?? item.Label} removed={removedCount} | BC={FormatBreadcrumbTrace()}");

            // If navigating back to a container view, re-populate from saved field
            if (item.IsContainerView && item.ContainerField != null)
            {
                RepopulateContainerView(item.ContainerField, item);
                RestoreCrumbView(item, cameBackFrom);
                StartReentryRecheck(item);   // [LEAD-LW-BACK-CACHED-ELEMENTS]
                return;
            }

            // Path-synthetic container crumb (IsContainerView but no live ContainerField,
            // from PathStepToBreadcrumbs): lazily re-hydrate the container view from a live
            // parent walk instead of falling through to a parent-grid re-walk.
            if (item.IsContainerView && item.ContainerField == null
                && await TryRepopulateSyntheticContainerAsync(item))
            {
                RestoreCrumbView(item, cameBackFrom);
                return;
            }

            // If navigating back to the GWorld actor-list root, re-display the
            // actor list. A deeper crumb sharing the world address (OwningWorld)
            // is NOT the root — it falls through to a normal instance walk.
            if (IsGWorldActorListRoot(item))
            {
                PopulateFromWorld(_cachedWorld!);
                RestoreCrumbView(item, cameBackFrom);
                return;
            }

            // Re-walk this object (pass ClassAddr for StructProperty navigation)
            var classAddr = string.IsNullOrEmpty(item.ClassAddr) ? null : item.ClassAddr;
            var result = await _dump.WalkInstanceAsync(item.Address, classAddr, arrayLimit: ArrayLimit, previewLimit: PreviewLimit, fillGaps: FillGaps);
            result = await AutoFillGapsRetryAsync(result, item.Address, classAddr);
            if (RenderSuperseded(item, "BC")) return;
            UpdateDisplay(result);

            RestoreCrumbView(item, cameBackFrom);
        }
        catch (Exception ex)
        {
            SetError(ex);
        }
        finally
        {
            IsLoading = false;
        }
    }

    /// <summary>Drop the forward history (a fresh navigation happened).</summary>
    private void ClearForwardStack()
    {
        if (_forwardStack.Count == 0) return;
        _forwardStack.Clear();
        CanGoForward = false;
    }

    /// <summary>Record a crumb that Back / a breadcrumb jump just removed, so
    /// Forward can put it back.</summary>
    private void PushForward(BreadcrumbItem crumb)
    {
        _forwardStack.Push(new ForwardStep(crumb, null));
        CanGoForward = true;
    }

    /// <summary>Record a whole spine that Back just stepped out of, so Forward can
    /// swap it back in. Sits on the SAME stack as the crumb steps so the two
    /// interleave in the order the user actually pressed Back.</summary>
    private void PushForwardSpine(SpineSnapshot spine)
    {
        _forwardStack.Push(new ForwardStep(null, spine));
        CanGoForward = true;
    }

    /// <summary>
    /// Swap the entire spine for <paramref name="crumbs"/>. Guarded, because the
    /// Clear+Add underneath would otherwise reach the CollectionChanged hook as a
    /// Reset followed by Adds — i.e. as a fresh navigation — and wipe the forward
    /// history that this very swap is a step of.
    /// </summary>
    private void ReplaceSpine(IReadOnlyList<BreadcrumbItem> crumbs)
    {
        _replayingHistory = true;
        try
        {
            Breadcrumbs.Clear();
            foreach (var bc in crumbs)
                Breadcrumbs.Add(bc);
        }
        finally { _replayingHistory = false; }
    }

    /// <summary>
    /// Snapshot the spine currently on screen so a re-rooting navigation can be
    /// undone by Back. Call BEFORE clearing the spine, and only from navigations
    /// that REPLACE the root — see <see cref="_replacedSpine"/> for the ones that
    /// deliberately don't.
    /// </summary>
    private void CaptureReplacedSpine()
    {
        if (Breadcrumbs.Count == 0) { _replacedSpine = null; return; }

        // Snapshot the view too, so the Back that restores this trail also restores
        // what was on screen. The list copy is shallow, so the capture lands on the
        // same crumb objects the restore will read.
        CaptureCrumbViewState();
        _replacedSpine = new SpineSnapshot(Breadcrumbs.ToList(), _cachedWorld);
    }

    /// <summary>[A4-REROOT-STALE-WARNING] What the re-root's walk said -- a freed / recycled / unreadable warning,
    /// a skipped gap-fill -- captured before the Back hint is added, so both re-root sites can compose with it.</summary>
    private string _reRootWalkStatus = "";

    /// <summary>[A4-REROOT-STALE-WARNING] The walk's own status, then the way back: the hint must not land over
    /// UpdateDisplay's freed/recycled warning, on the very paths that warning names as common.
    /// Never drops either half, and never assigns "" over a status.</summary>
    internal static string ComposeReRootStatus(string walkStatus, string hint)
        => string.IsNullOrEmpty(hint) ? walkStatus
         : string.IsNullOrEmpty(walkStatus) ? hint
         : $"{walkStatus}  ·  {hint}";

    /// <summary>
    /// One-line status telling the user that Back now leads out of a re-rooted spine.
    /// It is the ONLY affordance for it: the Back button carries no enabled-state (it
    /// is always clickable) and the breadcrumb strip shows the new spine, so without
    /// this the return path is invisible. Empty when there is nothing to go back to.
    /// </summary>
    private string ReRootedHint()
    {
        if (_replacedSpine is not { } prev || prev.Crumbs.Count == 0) return "";
        var leaf = prev.Crumbs[^1];
        var name = leaf.FieldName ?? leaf.Label;
        return string.IsNullOrEmpty(name)
            ? "← Back returns to the previous object"
            : $"← Back returns to {name}";
    }

    /// <summary>
    /// Snapshot what the user is looking at RIGHT NOW onto the current (deepest)
    /// breadcrumb, so Back / Forward / a breadcrumb jump can put it back: the rows
    /// they had selected (multi-select) and the topmost visible row as a scroll
    /// anchor.
    ///
    /// MUST run while the grid still shows THIS level — i.e. before Fields is
    /// repopulated. (IsLoading is safe to have flipped: it only shows a 2px
    /// ProgressBar, the DataGrid rows stay realised.)
    ///
    /// Reuses the bookmark carrier — <see cref="CaptureViewAnchor"/> is raised
    /// synchronously and the View fills <see cref="ViewAnchorRef.TopRow"/> before
    /// returning, so the value is readable on the next line.
    /// </summary>
    /// <param name="drilledRow">The row whose →/{}/[] button started this navigation,
    /// when there is one. Those are Buttons inside a DataGridTemplateColumn cell and
    /// Avalonia's Button marks PointerPressed handled, so clicking one need not select
    /// its row — without this the "highlight the row you drilled through on Back"
    /// affordance would be lost whenever nothing else was selected. Only consulted
    /// when the user had no selection of their own, which always wins.</param>
    private void CaptureCrumbViewState(LiveFieldValue? drilledRow = null)
    {
        if (Breadcrumbs.Count == 0) return;
        var crumb = Breadcrumbs[^1];

        // Prefer the multi-select snapshot; fall back to the single SelectedField
        // anchor, which the paths that set selection in code (match navigation,
        // element auto-scroll) update without a grid SelectionChanged round-trip;
        // then to the row that was drilled.
        var selected = _selectedFieldsSnapshot
            .Select(f => new BookmarkFieldRef(f.Name, f.Offset))
            .ToList();
        if (selected.Count == 0 && SelectedField != null)
            selected.Add(new BookmarkFieldRef(SelectedField.Name, SelectedField.Offset));
        if (selected.Count == 0 && drilledRow != null)
            selected.Add(new BookmarkFieldRef(drilledRow.Name, drilledRow.Offset));
        crumb.ViewSelectedFields = selected;

        var anchor = new ViewAnchorRef();
        CaptureViewAnchor?.Invoke(anchor);
        crumb.ViewTopRow = anchor.TopRow;
    }

    /// <summary>
    /// Put the grid back to what <paramref name="crumb"/> was showing when the user
    /// left it. Three rungs, most-faithful first:
    ///
    /// <list type="number">
    /// <item>A captured view state (multi-selection + top-row scroll anchor) and/or the
    /// row drilled through (<paramref name="cameBackFrom"/>), replayed through the
    /// bookmark restore path — it matches rows by name+offset with a name-only fallback
    /// and silently skips rows that are no longer there. A synthetic crumb (Locate in
    /// GWorld, a bookmark re-resolution) has no capture, so on Back it gets the drilled
    /// row alone.</item>
    /// <item>The legacy <see cref="BreadcrumbItem.ScrollHintFieldName"/> (the row the
    /// user clicked to drill in), for a restore that came back out of nothing: a crumb
    /// never left through a captured path, reached by Forward or a re-root.</item>
    /// <item>Nothing — no selection, grid stays at the top. Correct when the user had
    /// nothing selected, and ALSO the automatic outcome when a Forward re-walk found
    /// the object gone: rung 1 then matches no rows and degrades to this by itself.</item>
    /// </list>
    /// </summary>
    /// <param name="cameBackFrom">The crumb this navigation came back OUT of (Back's popped
    /// crumb; for a breadcrumb jump, the target's child on the old spine). Its field name and
    /// offset identify the row the user drilled through, which the View keeps on screen:
    /// replaying the top row alone scrolled it to the BOTTOM edge ("make visible"), leaving
    /// the drilled row below the viewport [LW-BACK-SCROLL].</param>
    private void RestoreCrumbView(BreadcrumbItem crumb, BreadcrumbItem? cameBackFrom = null)
    {
        var drilled = string.IsNullOrEmpty(cameBackFrom?.FieldName)
            ? null : new BookmarkFieldRef(cameBackFrom!.FieldName, cameBackFrom.FieldOffset);
        if (crumb.ViewSelectedFields is { Count: > 0 } || crumb.ViewTopRow != null || drilled != null)
        {
            ShowFixedElementsOf(crumb.ViewSelectedFields, crumb.ViewTopRow, drilled);
            RestoreBookmarkView?.Invoke(
                crumb.ViewSelectedFields ?? new List<BookmarkFieldRef>(), crumb.ViewTopRow, drilled);
            return;
        }
        if (!string.IsNullOrEmpty(crumb.ScrollHintFieldName))
            ScrollToFieldRequested?.Invoke(crumb.ScrollHintFieldName);
    }

    [RelayCommand]
    private async Task GoBackAsync()
    {
        // Cancel bookmark save mode on any navigation
        IsBookmarkSaveMode = false;

        // Back shows different (previous) data — drop the field-search filter.
        ClearFieldSearchForNavigation();

        // At the root of a spine that a RE-ROOTING navigation replaced (a bookmark
        // load, or an address re-root — the Go box / Find Refs / a cross-tab handoff):
        // step back out of it and restore the spine that was on screen before.
        //
        // This is the one Back that REPLACES the spine instead of truncating it, and
        // that is why it needs its own forward step. Clearing + refilling Breadcrumbs
        // reaches the invalidation hook as Reset-then-Add — a fresh navigation — so
        // without ReplaceSpine this Back would silently wipe the forward entries the
        // user had just built up walking OUT of this very spine, and grey the Forward
        // button on the one press that most obviously ought to be undoable.
        if (Breadcrumbs.Count < 2 && _replacedSpine != null)
        {
            try
            {
                ClearStatus();
                IsLoading = true;

                // Swap: the spine on screen becomes a Forward step, the saved one comes
                // back. Capture the view first so Forward re-renders this root with the
                // selection + scroll the user is leaving it with.
                CaptureCrumbViewState();
                var abandoned = new SpineSnapshot(Breadcrumbs.ToList(), _cachedWorld);
                var restore = _replacedSpine;
                _replacedSpine = null;   // consumed: the slot is one deep

                ReplaceSpine(restore.Crumbs);
                _cachedWorld = restore.CachedWorld;
                // Only offer Forward when there is something to go forward TO. The
                // spine can legitimately be EMPTY here: a re-root captures the outgoing
                // spine and clears the collection BEFORE validating the address, so a
                // typo in the Go box leaves an empty walker with a live slot. Back out
                // of that is right; a Forward back INTO an empty spine would walk the
                // "" address.
                if (abandoned.Crumbs.Count > 0)
                    PushForwardSpine(abandoned);

                // Set BEFORE the render dispatch, not after: all four render paths below
                // return early, and UpdateDisplay's freed/recycled warning must be able to
                // overwrite this rather than be overwritten by it.
                StatusText = "Returned to the previous view";
                _log.Info($"NAV←Back out of re-rooted spine | BC={FormatBreadcrumbTrace()}");

                var lastBc = Breadcrumbs.LastOrDefault();
                if (lastBc != null)
                {
                    if (lastBc.IsContainerView && lastBc.ContainerField != null)
                    {
                        RepopulateContainerView(lastBc.ContainerField, lastBc);
                        RestoreCrumbView(lastBc);
                        StartReentryRecheck(lastBc);   // [LEAD-LW-BACK-CACHED-ELEMENTS]
                        return;
                    }
                    if (lastBc.IsContainerView && lastBc.ContainerField == null
                        && await TryRepopulateSyntheticContainerAsync(lastBc))
                    {
                        RestoreCrumbView(lastBc);
                        return;
                    }
                    if (IsGWorldActorListRoot(lastBc))
                    {
                        PopulateFromWorld(_cachedWorld!);
                        RestoreCrumbView(lastBc);
                        return;
                    }
                    var classAddr = string.IsNullOrEmpty(lastBc.ClassAddr) ? null : lastBc.ClassAddr;
                    var result = await _dump.WalkInstanceAsync(
                        lastBc.Address, classAddr,
                        arrayLimit: ArrayLimit, previewLimit: PreviewLimit, fillGaps: FillGaps);
                    result = await AutoFillGapsRetryAsync(result, lastBc.Address, classAddr);
                    if (RenderSuperseded(lastBc, "Back(re-root)")) return;
                    UpdateDisplay(result);
                    RestoreCrumbView(lastBc);
                }
            }
            catch (Exception ex)
            {
                // The spine has already been swapped and the forward step pushed. That
                // is CONSISTENT — what is on screen is the restored spine, and Forward
                // still offers the one we left — so unlike GoForwardAsync's optimistic
                // push there is nothing to roll back here.
                SetError(ex);
            }
            finally
            {
                IsLoading = false;
            }
            return;
        }

        if (Breadcrumbs.Count < 2) return;

        // Re-check AOBMaker CE Plugin availability (detects CE start/close, cooldown-throttled)
        TryCheckAobMaker();

        // Snapshot the level we're leaving (grid still shows it) so Forward can
        // restore its selection + scroll position, then hand the crumb to the
        // forward history. RemoveAt raises a Remove, which the invalidation hook
        // deliberately ignores.
        CaptureCrumbViewState();
        var removed = Breadcrumbs[^1];
        Breadcrumbs.RemoveAt(Breadcrumbs.Count - 1);
        PushForward(removed);
        var prev = Breadcrumbs[^1];
        _log.Info($"NAV←Back removed={removed.FieldName ?? removed.Label} | BC={FormatBreadcrumbTrace()}");

        try
        {
            ClearStatus();
            IsLoading = true;

            // If going back to a container view, re-populate from saved field
            if (prev.IsContainerView && prev.ContainerField != null)
            {
                RepopulateContainerView(prev.ContainerField, prev);
                RestoreCrumbView(prev, removed);
                StartReentryRecheck(prev);   // [LEAD-LW-BACK-CACHED-ELEMENTS]
                return;
            }

            // Path-synthetic container crumb: re-hydrate from a live parent walk
            // (see TryRepopulateSyntheticContainerAsync) rather than re-walking to the parent grid.
            if (prev.IsContainerView && prev.ContainerField == null
                && await TryRepopulateSyntheticContainerAsync(prev))
            {
                RestoreCrumbView(prev, removed);
                return;
            }

            // If going back to the GWorld actor-list root, re-display the actor
            // list. A deeper crumb sharing the world address (OwningWorld) is not
            // the root — it falls through to a normal instance walk below.
            if (IsGWorldActorListRoot(prev))
            {
                PopulateFromWorld(_cachedWorld!);
                RestoreCrumbView(prev, removed);
                return;
            }

            var classAddr = string.IsNullOrEmpty(prev.ClassAddr) ? null : prev.ClassAddr;
            var result = await _dump.WalkInstanceAsync(prev.Address, classAddr, arrayLimit: ArrayLimit, previewLimit: PreviewLimit, fillGaps: FillGaps);
            result = await AutoFillGapsRetryAsync(result, prev.Address, classAddr);
            if (RenderSuperseded(prev, "Back")) return;
            UpdateDisplay(result);

            RestoreCrumbView(prev, removed);
        }
        catch (Exception ex)
        {
            SetError(ex);
        }
        finally
        {
            IsLoading = false;
        }
    }

    /// <summary>
    /// Browser-style Forward: undo the last Back (or breadcrumb jump), whichever kind
    /// it was. A crumb step carries everything needed to re-render its level, so it is
    /// pushed back onto the spine and rendered through the same four cases Back uses;
    /// a spine step swaps the whole spine back in and re-arms
    /// <see cref="_replacedSpine"/>, so the Back that produced it stays available.
    ///
    /// Unlike Back, this re-READS the object from the game, so the level may have
    /// changed underneath us — UE can free or recycle a UObject while the user is
    /// elsewhere. That degrades in two layers: a class-name mismatch is reported and
    /// the (now meaningless) selection is dropped, and a merely-changed field list is
    /// absorbed by the restore ladder, which skips rows it can't match. Container
    /// levels re-render from cached element data first, then re-read their owner
    /// ([LEAD-LW-BACK-CACHED-ELEMENTS]) and render again only when the container changed.
    /// </summary>
    [RelayCommand]
    private async Task GoForwardAsync()
    {
        if (_forwardStack.Count == 0) return;

        // Cancel bookmark save mode on any navigation (mirrors Back).
        IsBookmarkSaveMode = false;

        // Forward shows different (next) data — drop the field-search filter.
        ClearFieldSearchForNavigation();

        // Re-check AOBMaker CE Plugin availability (detects CE start/close, cooldown-throttled)
        TryCheckAobMaker();

        // Snapshot the level we're leaving so an immediate Back returns to it intact.
        CaptureCrumbViewState();

        var step = _forwardStack.Pop();
        CanGoForward = _forwardStack.Count > 0;

        BreadcrumbItem next;
        if (step.Spine is { } spine)
        {
            // Spine step — the mirror image of the Back that produced it. What is on
            // screen goes back into the one-deep re-root slot so that Back can step
            // out again, and the saved spine is swapped in whole. Nothing is appended:
            // these crumbs do not belong to the spine we are leaving.
            _replacedSpine = new SpineSnapshot(Breadcrumbs.ToList(), _cachedWorld);
            ReplaceSpine(spine.Crumbs);
            _cachedWorld = spine.CachedWorld;

            next = Breadcrumbs.LastOrDefault() ?? new BreadcrumbItem();
            _log.Info($"NAV→Fwd spine ({spine.Crumbs.Count} crumbs) left={_forwardStack.Count} | BC={FormatBreadcrumbTrace()}");
        }
        else
        {
            next = step.Crumb!;
            // Re-pushing a crumb is a replay, not a fresh navigation — suppress the
            // CollectionChanged invalidation hook so the REST of the forward history
            // survives and the user can keep going forward.
            _replayingHistory = true;
            try { Breadcrumbs.Add(next); }
            finally { _replayingHistory = false; }

            _log.Info($"NAV→Fwd {next.FieldName ?? next.Label} left={_forwardStack.Count} | BC={FormatBreadcrumbTrace()}");
        }

        try
        {
            ClearStatus();
            IsLoading = true;

            // Container view with a live field: re-render from the cached elements, then re-check them -- a container
            // that reallocated since they were read leaves its addresses stale. [LEAD-LW-BACK-CACHED-ELEMENTS]
            if (next.IsContainerView && next.ContainerField != null)
            {
                RepopulateContainerView(next.ContainerField, next);
                RestoreCrumbView(next);
                StartReentryRecheck(next);
                return;
            }

            // Path-synthetic container crumb: re-hydrate from a live parent walk.
            if (next.IsContainerView && next.ContainerField == null
                && await TryRepopulateSyntheticContainerAsync(next))
            {
                RestoreCrumbView(next);
                return;
            }

            if (IsGWorldActorListRoot(next))
            {
                PopulateFromWorld(_cachedWorld!);
                RestoreCrumbView(next);
                return;
            }

            var classAddr = string.IsNullOrEmpty(next.ClassAddr) ? null : next.ClassAddr;
            var result = await _dump.WalkInstanceAsync(next.Address, classAddr,
                arrayLimit: ArrayLimit, previewLimit: PreviewLimit, fillGaps: FillGaps);
            result = await AutoFillGapsRetryAsync(result, next.Address, classAddr);
            if (RenderSuperseded(next, "Fwd")) return;
            UpdateDisplay(result);

            // Honest degrade: a class-name mismatch means the address now holds a
            // DIFFERENT object, so restoring the old selection would dress up wrong data
            // as a successful return. This is the class half of the bookmark load's check;
            // its object-name half cannot run here, as no crumb records its object's name.
            // TargetClassName is empty on crumbs pushed before the class was known,
            // so only compare when we actually have one.
            if (!string.IsNullOrEmpty(next.TargetClassName)
                && !string.Equals(CurrentClassName, next.TargetClassName, StringComparison.Ordinal))
            {
                StatusText = "Forward: object changed — selection not restored";
                _log.Warn($"NAV→Fwd class mismatch at {next.Address}: " +
                          $"expected {next.TargetClassName}, got {CurrentClassName}");
                return;
            }

            RestoreCrumbView(next);
        }
        catch (Exception ex)
        {
            // Undo the optimistic move. Back can afford to leave its spine truncated
            // on failure — that spine is still CONSISTENT — but Forward would leave a
            // level sitting on the spine that never rendered. Put the user back where
            // they pressed the button, with the step still available to retry.
            if (step.Spine is { } failedSpine)
            {
                // Spine step: the swap already happened and _replacedSpine holds the
                // spine we came from, so putting it back is the same swap reversed.
                if (_replacedSpine is { } cameFrom)
                {
                    ReplaceSpine(cameFrom.Crumbs);
                    _cachedWorld = cameFrom.CachedWorld;
                }
                _replacedSpine = null;
                PushForwardSpine(failedSpine);
            }
            else if (Breadcrumbs.Count > 0 && ReferenceEquals(Breadcrumbs[^1], next))
            {
                // (Remove doesn't trip the invalidation hook; the re-push is guarded
                // for symmetry with the Add above.)
                _replayingHistory = true;
                try { Breadcrumbs.RemoveAt(Breadcrumbs.Count - 1); }
                finally { _replayingHistory = false; }
                PushForward(next);
            }
            SetError(ex);
        }
        finally
        {
            IsLoading = false;
        }
    }

    /// <summary>The last OBJECT crumb — not a container view, not an inline struct (those carry a
    /// ClassAddr) — whose address is <paramref name="addr"/>, or null. [A4-PARENT-CRUMB-VTABLE]</summary>
    private BreadcrumbItem? LastObjectCrumbAt(string addr)
    {
        ulong a = ParseHexAddr(addr);
        if (a == 0) return null;
        for (int i = Breadcrumbs.Count - 1; i >= 0; i--)
        {
            var bc = Breadcrumbs[i];
            if (!bc.IsContainerView && string.IsNullOrEmpty(bc.ClassAddr) && ParseHexAddr(bc.Address) == a)
                return bc;
        }
        return null;
    }

    [RelayCommand]
    private async Task GoToParentAsync()
    {
        if (string.IsNullOrEmpty(CurrentOuterAddr) || CurrentOuterAddr == "0x0") return;

        // [A4-PARENT-CRUMB-VTABLE] An Outer is reached by a BACK-reference: no forward offset leads
        // from the child to it. When it is already on the spine, going to it IS a breadcrumb jump,
        // which keeps a GWorld spine forward-walkable (Actor › RootComponent › Parent lands back on
        // the Actor crumb, restart-stable). Otherwise the crumb below is an offset-less hop.
        // ⛔ Not -1 unconditionally: both XML exports re-anchor at the last -1 hop BEFORE their cycle
        // collapse, so the Actor › RootComponent › Parent case would lose its GWorld root.
        // Not onto the synthetic GWorld root: its view is the cached actor list, not the UWorld
        // object, and Parent asks to walk the Outer AS AN INSTANCE (IsGWorldActorListRoot's doc
        // calls that swap a defect). That case takes the offset-less hop below.
        var onSpine = LastObjectCrumbAt(CurrentOuterAddr);
        if (onSpine != null && !IsGWorldActorListRoot(onSpine))
        {
            _log.Info($"NAV↑Parent {CurrentOuterAddr} is already on the spine — jumping to that crumb");
            await NavigateToBreadcrumbAsync(onSpine);
            return;
        }

        // Parent (Outer) is a different object — drop the field-search filter.
        ClearFieldSearchForNavigation();

        // Snapshot the level being left so a Back from the parent restores the
        // selection + scroll position instead of landing on a blank grid.
        CaptureCrumbViewState();

        try
        {
            ClearStatus();
            IsLoading = true;

            // Navigate to the parent (OuterPrivate) object
            var parentAddr = CurrentOuterAddr;

            // Add current object as a breadcrumb before navigating up
            // so user can go back down via breadcrumbs
            Breadcrumbs.Add(new BreadcrumbItem
            {
                Address = parentAddr,
                Label = !string.IsNullOrEmpty(CurrentOuterName) ? CurrentOuterName : "Parent",
                IsPointerDeref = true,
                // [A4-PARENT-CRUMB-VTABLE] -1, the offset-less-hop marker the GWorld actor list and
                // PathStepToBreadcrumbs already use: CE exports then re-root at the parent's own
                // address. 0 with a dereference would claim [child + 0], the child's vtable, and
                // every parent record would be applied to it.
                FieldOffset = -1,
                FieldName = "Outer",
            });

            var parentCrumb = Breadcrumbs[^1];
            var result = await _dump.WalkInstanceAsync(parentAddr, arrayLimit: ArrayLimit, previewLimit: PreviewLimit, fillGaps: FillGaps);
            result = await AutoFillGapsRetryAsync(result, parentAddr);
            if (RenderSuperseded(parentCrumb, "Parent")) return;
            UpdateDisplay(result);
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error($"Failed to navigate to parent {CurrentOuterAddr}", ex);
        }
        finally
        {
            IsLoading = false;
        }
    }

    // === Find References (reverse pointer scan) ===
    //
    // OuterPrivate / Parent gives the naming-hierarchy parent (often
    // /Engine/Transient for runtime-spawned objects), not the logical
    // gameplay owner. Find References reverse-scans every UObject for
    // pointers to the current one, surfacing answers like "this Item is
    // PlayerInventory.Items[3]". Results render in a panel above the
    // field grid; user clicks Open to navigate to that owner.

    [ObservableProperty] private ObservableCollection<ReferenceMatch> _references = new();
    [ObservableProperty] private bool _hasReferences;
    [ObservableProperty] private string _referencesHeader = "";

    // === Owned objects (by Outer) === [LW-OWNED-OBJECTS]
    // What the current object owns as Outer, whether or not a field points there: a GameInstance's subsystems sit in a
    // C++ map no property describes, so neither the field list nor Find Refs shows that link.
    [ObservableProperty] private ObservableCollection<InstanceResult> _ownedObjects = new();
    [ObservableProperty] private bool _hasOwnedObjects;
    [ObservableProperty] private string _ownedObjectsHeader = "";

    // The name the list was made for, for the status line of an Open from it: the list outlives navigation inside
    // the object, so the current name may be another's by then.
    private string _ownedScanName = "";

    [RelayCommand]
    private async Task FindOwnedObjectsAsync()
    {
        if (string.IsNullOrEmpty(CurrentAddress) || CurrentAddress == "0x0") return;

        // Snapshot what the list is about before the await, as Find Refs does: the walk runs on the bulk lane and the
        // user can be elsewhere by the time it lands.
        var scanAddr  = CurrentAddress;
        var scanCrumb = CurrentCrumb;
        var scanName  = ScannedObjectName(scanCrumb);

        try
        {
            ClearStatus();
            IsLoading = true;
            StatusText = Res.Get("str.LiveWalker.OwnedSearching");

            var result = await _dump.FindObjectsWithOuterAsync(scanAddr);

            if (CurrentAddress != scanAddr || !ReferenceEquals(CurrentCrumb, scanCrumb))
            {
                StatusText = Res.Format("str.LiveWalker.OwnedDiscarded", scanName);
                _log.Info($"FindOwnedObjects: {scanAddr} -> {result.Objects.Count} DISCARDED (walker moved)");
                return;
            }

            OwnedObjects.Clear();
            foreach (var o in result.Objects)
                OwnedObjects.Add(o);
            _ownedScanName = scanName;

            var suffix = "";
            if (result.Truncated)
                suffix += "  " + Res.Format("str.LiveWalker.OwnedCapped", OwnedObjects.Count);
            if (result.Aborted)
                suffix += "  " + Res.Get("str.LiveWalker.OwnedAborted");

            // An empty list still shows the panel, so the user sees the walk ran.
            HasOwnedObjects = true;
            if (OwnedObjects.Count > 0)
            {
                OwnedObjectsHeader = Res.Format("str.LiveWalker.OwnedHeader", scanName, OwnedObjects.Count) + suffix;
                StatusText = Res.Format("str.LiveWalker.OwnedFound", OwnedObjects.Count, scanName) + suffix;
            }
            else
            {
                OwnedObjectsHeader = Res.Format("str.LiveWalker.OwnedHeaderNone", scanName) + suffix;
                StatusText = Res.Format("str.LiveWalker.OwnedNone", scanName) + suffix;
            }
            _log.Info($"FindOwnedObjects: {scanAddr} -> {OwnedObjects.Count} of {result.Scanned} scanned"
                      + (result.Truncated ? " (capped)" : "") + (result.Aborted ? " (cut short)" : ""));
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error($"FindOwnedObjects failed for {scanAddr}", ex);
        }
        finally
        {
            IsLoading = false;
        }
    }

    [RelayCommand]
    private void ClearOwnedObjects()
    {
        OwnedObjects.Clear();
        HasOwnedObjects = false;
        OwnedObjectsHeader = "";
    }

    [RelayCommand]
    private async Task OpenOwnedObjectAsync(InstanceResult? row)
    {
        if (row == null || string.IsNullOrEmpty(row.Address)) return;
        var owner = _ownedScanName;

        await NavigateToAddressAsync(row.Address);

        // After the navigation, which opens with ClearStatus().
        if (Breadcrumbs.Count > 0)
        {
            var where = Res.Format("str.LiveWalker.OwnedOpened", row.Name, owner);
            var back = ReRootedHint();
            var line = string.IsNullOrEmpty(back) ? where : $"{where}  ·  {back}";
            StatusText = ComposeReRootStatus(_reRootWalkStatus, line);
        }
    }

    // Optional scroll-to hint applied once the next WalkInstance result
    // populates the Fields collection. Used by Open-from-references so the
    // user lands directly on the field that holds the pointer.
    private string? _pendingScrollFieldName;

    // Value Search cross-nav focus: the owning property's byte offset to
    // scroll to once the next walk result populates Fields. Field NAMES
    // aren't unique (inherited members, map .Key/.Value), so Value Search
    // matches the row by OFFSET; the by-name hint above stays for Find Refs.
    private int? _pendingScrollFieldOffset;

    // Optional auto-drill index applied alongside _pendingScrollFieldName.
    // When >= 0 and the resolved field is container-navigable, the post-
    // load handler navigates into the container view AND sets a follow-up
    // scroll hint for the element entry "[N]" so Open-from-Find-Refs lands
    // directly on the matched element instead of stopping at the container.
    private int _pendingDrillElementIndex = -1;

    /// <summary>
    /// [LW-CONTAINER-VIEW-CLASSNAME-ACTIONS] The name of what a reference scan from this view is about. A container view
    /// scans its owner -- a container is not a UObject, and only its owner points at its buffer -- while its header
    /// names the container, so the scan is named by the owner's name the crumb learned; without one, the address.
    /// </summary>
    private string ScannedObjectName(BreadcrumbItem? crumb)
        => crumb is not { IsContainerView: true } ? CurrentObjectName
         : crumb.OwnerName.Length > 0 ? crumb.OwnerName
         : crumb.Address;

    /// <summary>A crumb of an inline struct, walked at an address with its UScriptStruct: not a UObject, so its walk's
    /// name is the struct's type or whatever FName its bytes decode to, and its view is named by the crumb's label (set
    /// from the field at the drill).</summary>
    private static bool IsInlineStructCrumb(BreadcrumbItem crumb)
        => !crumb.IsPointerDeref && !string.IsNullOrEmpty(crumb.ClassAddr);

    /// <summary>[LW-CONTAINER-VIEW-CLASSNAME-ACTIONS] The name the view of <paramref name="ownerCrumb"/>'s object shows,
    /// given a fresh walk of it: what a container crumb's <see cref="BreadcrumbItem.OwnerName"/> is re-learned as.</summary>
    private static string OwnerViewName(BreadcrumbItem? ownerCrumb, string walkedName)
        => ownerCrumb != null && IsInlineStructCrumb(ownerCrumb) ? ownerCrumb.Label : walkedName;

    [RelayCommand]
    private async Task FindReferencesAsync()
    {
        if (string.IsNullOrEmpty(CurrentAddress) || CurrentAddress == "0x0") return;

        // Snapshot WHAT this scan is about, before the await. find_refs_to_uobject runs on
        // the BULK lane (LaneRoutingPipeClient) while walk_instance runs on the interactive
        // one, with no ordering between them, and the DLL-side scan has a 30-second
        // deadline — so the user can be somewhere else entirely by the time it lands.
        // Nothing gates the panel meanwhile: IsLoading is bound only to a ProgressBar's
        // IsVisible, never to IsEnabled.
        //
        // The header must be composed from THIS snapshot, not from live VM state, or it
        // reads "References to <wherever you are now>" over the rows of the object you
        // scanned. That is not cosmetic: Open on such a row pre-arms the scroll hint from
        // the referring field and re-roots the walker, so the user gets a real navigation
        // into an object that references something else entirely.
        var scanAddr   = CurrentAddress;
        var scanCrumb  = CurrentCrumb;
        var scanName   = ScannedObjectName(scanCrumb);

        try
        {
            ClearStatus();
            IsLoading = true;
            StatusText = "Searching for references…";

            var result = await _dump.FindReferencesToUObjectAsync(scanAddr);

            // Address alone is NOT an identity here: a container drill pushes a crumb and
            // changes CurrentObjectName while leaving CurrentAddress untouched, which is
            // exactly the "References to Items" mislabel. Compare the crumb by reference.
            if (CurrentAddress != scanAddr || !ReferenceEquals(CurrentCrumb, scanCrumb))
            {
                StatusText = $"Reference scan for {scanName} finished, but you navigated away — results discarded.";
                _log.Info($"FindReferences: {scanAddr} -> {result.References.Count} matches DISCARDED (walker moved)");
                return;
            }

            References.Clear();
            foreach (var r in result.References)
                References.Add(r);
            HasReferences = References.Count > 0;

            string scanSuffix = "";
            if (result.Scan is { } cs && cs.ObjectsTotal > 0)
            {
                scanSuffix = cs.DeadlineHit
                    ? $"  [scanned {cs.ObjectsScanned}/{cs.ObjectsTotal} in {cs.DurationMs}ms — {PartialResultNotice.DeadlineClause}]"
                    : $"  [scanned {cs.ObjectsScanned}/{cs.ObjectsTotal} in {cs.DurationMs}ms]";
            }

            if (HasReferences)
            {
                if (result.Scan is { CapHit: true } full)
                    scanSuffix += "  " + Res.Format("str.LiveWalker.RefsListFull", full.Cap);
                if (result.Scan is { SparseUnlocated: > 0 } su)   // [P1-SPARSEDELEGATE-REFS] these may not be all
                    scanSuffix += $"  [{su.SparseUnlocated} sparse delegate(s) unreadable — their bindings are missing]";
                if (result.Scan is { SparseSkipped: true })        // [R7-A-01]
                    scanSuffix += "  [sparse-delegate bindings not read — their storage was not located or decoded on this build]";
                ReferencesHeader = $"References to {scanName} ({References.Count})" + scanSuffix;
                StatusText = $"Found {References.Count} reference(s)" + scanSuffix;
                _log.Info($"FindReferences: {scanAddr} -> {References.Count} matches{scanSuffix}");
            }
            else
            {
                ReferencesHeader = $"References to {scanName} (none found)" + scanSuffix;
                HasReferences = true;  // Show empty panel so user sees scan completed
                StatusText = NoReferencesStatus(result.Scan) + scanSuffix;   // [P1-SPARSEDELEGATE-REFS]
                _log.Info($"FindReferences: {scanAddr} -> 0 matches{scanSuffix}");
            }
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error($"FindReferences failed for {scanAddr}", ex);
        }
        finally
        {
            IsLoading = false;
        }
    }

    /// <summary>[P1-SPARSEDELEGATE-REFS] The status line for a scan that found nothing. Its hint blames the GAME ("a
    /// non-reflected pointer"), which is honest only after a COMPLETE scan: not after the deadline or a faulted worker,
    /// and not when sparse delegates were found whose bindings could not be read -- those
    /// are missing from the result, not absent from the game. An older DLL sends neither signal and keeps the hint.</summary>
    internal static string NoReferencesStatus(ContainerScanStats? scan)
    {
        var gaps = new List<string>();
        if (scan is { DeadlineHit: true })
            gaps.Add("the scan did not finish");
        if (scan is { SparseUnlocated: > 0 } s)
            gaps.Add($"{s.SparseUnlocated} sparse delegate(s) could not be read, so their bindings are missing");
        if (scan is { SparseSkipped: true })   // [R7-A-01]
            gaps.Add("sparse-delegate bindings were not read (their storage was not located or decoded on this build)");
        return gaps.Count == 0
            ? "No references found — likely held by a non-reflected pointer (TUniquePtr / raw pointer / non-UObject struct)"
            : "No references found in what was read — " + string.Join("; ", gaps)
              + ". That is not evidence that nothing points here.";
    }

    [RelayCommand]
    private void ClearReferences()
    {
        References.Clear();
        HasReferences = false;
        ReferencesHeader = "";
    }

    [RelayCommand]
    private void ShowRelatedObjects()
    {
        if (string.IsNullOrEmpty(CurrentAddress) || CurrentAddress == "0x0") return;
        NavigateToRelatedObjects?.Invoke(CurrentAddress);
    }

    [RelayCommand]
    private async Task OpenReferenceOwnerAsync(ReferenceMatch? match)
    {
        if (match == null || string.IsNullOrEmpty(match.OwnerAddress)) return;

        // Pre-arm the scroll hint so when the new owner's Fields list
        // populates we auto-select the field that held the pointer.
        var firstSegment = (match.FieldName ?? "").Split('.')[0];
        _pendingScrollFieldName = string.IsNullOrEmpty(firstSegment) ? null : firstSegment;

        // Container hits (Array/Map/Set element) — pre-arm the drill index
        // so the post-load handler also navigates into the container view
        // and lands on element "[N]". Only auto-drill when the FieldName
        // refers DIRECTLY to the container (or "<Container>.Key" /
        // "<Container>.Value" for map-side hits) — nested struct paths
        // like "Stats.Equipment" require a manual struct drill the user
        // has to do themselves, so we don't auto-drill those.
        var fieldName = match.FieldName ?? "";
        var canAutoDrill = match.ElementIndex >= 0
            && !string.IsNullOrEmpty(firstSegment)
            && (fieldName == firstSegment
                || fieldName == firstSegment + ".Key"
                || fieldName == firstSegment + ".Value");
        _pendingDrillElementIndex = canAutoDrill ? match.ElementIndex : -1;

        await NavigateToAddressAsync(match.OwnerAddress);

        // Status hint so the user knows where to look on the new page (the field
        // that's holding the pointer), plus the way back out of the re-root.
        //
        // Set AFTER the navigation, not before: NavigateToAddressAsync opens with
        // ClearStatus(), so a hint set earlier would be written and wiped within the
        // same click.
        if (Breadcrumbs.Count > 0)
            StatusText = ComposeReRootStatus(_reRootWalkStatus, BuildOpenedRefStatus(match));   // [A4-REROOT-STALE-WARNING]
    }

    /// <summary>Status line for an Open-from-Find-Refs landing: where the pointer was
    /// held, then how to get back.</summary>
    private string BuildOpenedRefStatus(ReferenceMatch match)
    {
        var where = $"Opened {match.OwnerName} — held the previous object in '{match.FieldName}'"
                  + (match.ElementIndex >= 0 ? $"[{match.ElementIndex}]" : "");
        var back = ReRootedHint();
        return string.IsNullOrEmpty(back) ? where : $"{where}  ·  {back}";
    }

    [RelayCommand]
    private async Task NavigateToAddressAsync(string? addr)
    {
        if (string.IsNullOrEmpty(addr)) return;

        // Drop stale Find Refs auto-drill state if a different navigation
        // path takes over before the chained drill kicks in. Guarded:
        // OpenReferenceOwnerAsync sets _pendingDrillElementIndex *before*
        // calling NavigateToAddressAsync, so we mustn't clobber it on the
        // call this command receives from that method. Detection: the
        // pending hint set by OpenReferenceOwnerAsync is non-empty.
        // NavigateToInstanceFieldAsync (Value Search) pre-arms the same
        // drill index alongside _pendingScrollFieldOffset, so preserve it
        // for that path too.
        if (string.IsNullOrEmpty(_pendingScrollFieldName) && !_pendingScrollFieldOffset.HasValue)
            _pendingDrillElementIndex = -1;

        int reRoot = -1;   // [A4-NAV-BACKFIRST-GRAFT] see ReleaseLeftoverGrid
        try
        {
            ClearStatus();
            _reRootWalkStatus = "";
            IsLoading = true;
            StopAutoRefreshTimer();
            // This is a RE-ROOT: the spine below is about to be thrown away wholesale,
            // not truncated, so Back has nothing to pop.
            // Hand the outgoing spine to the one-deep re-root slot and Back can put the
            // user back where they were — which matters most on the paths that reach
            // here from a single click: the Find Refs owner drill, and every cross-tab
            // "Open in Live Walker" handoff.
            CaptureReplacedSpine();
            IsBookmarkSaveMode = false;
            Breadcrumbs.Clear();
            reRoot = ++_reRootGen;
            // Stale references panel from a previous lookup target shouldn't
            // hang around when we navigate elsewhere — references are
            // about the now-current UObject, not the new one.
            References.Clear();
            HasReferences = false;
            ClearOwnedObjects();

            // Normalize address: supports CE formats like "module.exe"+offset,
            // quoted module names ("module.exe"+offset), and plain hex.
            // Strict validation — garbage like "0xlkaskdlaj" surfaces as a clean
            // status message instead of silently navigating to address 0.
            if (!AddressHelper.TryNormalizeAddress(addr, _engineState?.ModuleBase, out var normalizedAddr,
                    _engineState?.ModuleName, _engineState?.CeModuleName))
            {
                StatusText = AddressHelper.RefusalText(addr, _engineState?.ModuleName, _engineState?.CeModuleName);
                ReleaseLeftoverGrid(reRoot);
                return;
            }

            await NavigateToAsync(normalizedAddr, "Custom", 0, "Custom", isPointer: true,
                                  // Go box / bookmark / cross-tab handoff: re-roots via
                                  // Breadcrumbs.Clear() above, so no parent is expected.
                                  expectedParent: null);
            _reRootWalkStatus = StatusText;   // what UpdateDisplay said about the object it walked
            StatusText = ComposeReRootStatus(_reRootWalkStatus, ReRootedHint());
        }
        catch (Exception ex)
        {
            if (reRoot >= 0) ReleaseLeftoverGrid(reRoot);
            SetError(ex);
            _log.Error($"Failed to navigate to {addr}", ex);
        }
        finally
        {
            IsLoading = false;
        }
    }

    /// <summary>
    /// Navigate to a UObject instance and focus the field that produced a
    /// Value Search candidate. The owning property row is matched by byte
    /// OFFSET (field names aren't unique — inherited members + map
    /// .Key/.Value collide); if the candidate is a container element (display
    /// name ends in "[N]") the matched container is drilled and the element
    /// row [N] is selected. Falls back to a plain navigation when the field
    /// can't be located as a top-level row (e.g. a hit inside a nested
    /// struct, which the user must drill manually — same as Find Refs).
    /// </summary>
    public async Task NavigateToInstanceFieldAsync(string? addr, int fieldOffset, string? fieldName)
    {
        if (string.IsNullOrEmpty(addr)) return;
        // A container path (e.g. "Cargo[3].ItemId" or the deep
        // "SaveSlotList[0]...Tunes[2]") can't be reached by the single
        // offset/element pending-scroll — deep candidates carry fieldOffset=0,
        // which would otherwise mis-select the first offset-0 field. Walk the
        // owner then drill the full path explicitly (shared with LocateInGWorld).
        if (TryParseContainerPath(fieldName, out var pathSegs))
        {
            _pendingScrollFieldOffset = null;
            _pendingScrollFieldName = null;
            _pendingDrillElementIndex = -1;
            await NavigateToAddressAsync(addr);
            await DrillDisplayPathAsync(pathSegs);
            return;
        }
        // Pre-arm focus state BEFORE navigating; the post-walk UpdateDisplay
        // handler consumes it once Fields is populated. (Mirrors how
        // OpenReferenceOwnerAsync pre-arms the by-name hint for Find Refs.)
        _pendingScrollFieldOffset = fieldOffset;
        _pendingDrillElementIndex = ParseElementIndexSuffix(fieldName ?? "");
        await NavigateToAddressAsync(addr);
    }

    /// <summary>Depth below which deep objects (e.g. GAS attributes, ~7 hops from
    /// GWorld) are likely missed, so a locate at a smaller depth warrants a heads-up
    /// before it runs.</summary>
    private const int RecommendedGWorldLocateDepth = 7;

    /// <summary>Session-scoped: the low-depth locate warning is shown at most once
    /// (firing on every locate would be noise — the default depth resolves most
    /// objects). Reset only by restarting the app.</summary>
    private bool _lowDepthLocateWarned;

    /// <summary>
    /// "Locate in GWorld": compute the shortest pointer chain from the live
    /// UWorld down to <paramref name="objectAddr"/> (the owning UObject), then
    /// REPLACE the breadcrumb spine with that path and land on the target.
    ///
    /// <paramref name="stopAtParent"/> distinguishes the two behaviours:
    ///   • false (land ON the target — Value Search / Snapshot / SPC AND the
    ///     Instance Finder selected object): build the full GWorld→…→target
    ///     spine, open the target node, and (for a container VALUE) scroll to /
    ///     drill the value field (<paramref name="scrollFieldOffset"/> /
    ///     <paramref name="scrollFieldName"/> "[N]").
    ///   • true  (stop at the PARENT — Interesting Funcs "where do instances of
    ///     this class live"): drop the final node, land on the holder, and
    ///     highlight the pointer field that leads to the target.
    ///
    /// On failure the reason is surfaced via <see cref="LocateFailureMessage"/> as a
    /// prominent in-grid banner (a user-initiated cancel keeps the current view and
    /// uses the mild top status line instead).
    /// </summary>
    public async Task LocateInGWorldAsync(string? objectAddr, int scrollFieldOffset,
                                          string? scrollFieldName, bool stopAtParent,
                                          CancellationToken ct = default, string rootKind = "gworld")
    {
        if (string.IsNullOrEmpty(objectAddr)) return;

        // Proactive heads-up (once per session) when the depth is below where deep
        // objects typically sit — the BFS is depth-bounded, so a too-small depth
        // silently misses reachable-but-deep targets (GAS attributes are ~7 hops).
        // Ask before wasting a search; the user can Cancel to raise the depth / enable
        // Deep first.
        if (GWorldLocateDepth < RecommendedGWorldLocateDepth && !_lowDepthLocateWarned)
        {
            _lowDepthLocateWarned = true;   // set first so a re-entrant locate can't re-ask
            bool proceed = await UE5DumpUI.Views.ConfirmDialog.ShowAsync(
                "Locate depth may be too small",
                $"'Locate in GWorld depth' is set to {GWorldLocateDepth}. The search is "
                + $"depth-bounded, so deeper objects — e.g. GAS attributes sit ~{RecommendedGWorldLocateDepth} "
                + "hops from GWorld — may not be found at this depth. Raise 'Locate in GWorld depth' "
                + "in Options ⚙ (and/or enable Deep) for a better chance, or proceed anyway at depth "
                + $"{GWorldLocateDepth}?",
                confirmText: "Proceed anyway",
                cancelText: "Cancel");
            if (!proceed) return;
        }

        // User-facing label for the chosen BFS root ("GWorld" vs "GameEngine").
        string rootLabel = rootKind == "engine" ? "GameEngine" : "GWorld";
        LocateFailureTitle = $"Locate in {rootLabel} failed";
        try
        {
            ClearStatus();
            IsLoading = true;
            StopAutoRefreshTimer();
            _replacedSpine = null;   // Locate re-spines the SAME object — see _replacedSpine
            IsBookmarkSaveMode = false;

            var path = await _dump.FindPathFromGWorldAsync(objectAddr, objectAddr, GWorldLocateDepth, ct, rootKind,
                GWorldLocateDeep, GWorldLocateDeep ? kGWorldDeepContainerDepth : 1);

            if (!path.Found)
            {
                if (path.Status == "cancelled")
                {
                    // User-initiated cancel — preserve the current view and report
                    // it as a mild top-line status (not a failure banner).
                    StatusText = GWorldPathFailureStatus(path, rootLabel);
                    return;
                }
                // Don't leave the previous object on screen as if it were the
                // result — clear it and raise a prominent failure banner so the
                // empty grid doesn't read as "nothing loaded yet".
                ClearDisplayedNode();
                LocateFailureMessage = GWorldPathFailureStatus(path, rootLabel);
                return;
            }

            BuildBreadcrumbSpineFromPath(path, objectAddr, stopAtParent, rootKind);

            // Value inside a container path (Value Search / SPC "Array[N]...[M]",
            // e.g. "SaveSlotList[1].GP" or the deep
            // "SaveSlotList[0].MsTuneData.MsTunes[0].WeaponTuneList[0].Tunes[2]"):
            // the single-shot pending-scroll can't chain container → element →
            // inner field across multiple "[N]" levels, so drill the full path
            // explicitly after reaching the owner — parity with the Instance
            // Finder structured-chain deep-drill.
            // requireIndex:false so a pure nested-struct path (camera POV fields:
            // "CameraCachePrivate.POV.Location") also drills, not just container "[N]".
            if (!stopAtParent && TryParseContainerPath(scrollFieldName, out var pathSegs, requireIndex: false))
            {
                _pendingScrollFieldOffset = null;
                _pendingScrollFieldName = null;
                _pendingDrillElementIndex = -1;

                var ownerCrumb = Breadcrumbs[^1];
                var ownerAddr = ownerCrumb.Address;
                var ownerResult = await _dump.WalkInstanceAsync(ownerAddr, arrayLimit: ArrayLimit,
                                                                previewLimit: PreviewLimit, fillGaps: FillGaps, ct: ct);
                ownerResult = await AutoFillGapsRetryAsync(ownerResult, ownerAddr);
                if (RenderSuperseded(ownerCrumb, "Locate")) return;
                UpdateDisplay(ownerResult);

                bool landed = await DrillDisplayPathAsync(pathSegs);
                // Fall back to the byte-offset scroll ONLY when the drill failed
                // WITHOUT navigating away — i.e. the first path segment isn't a field
                // on THIS object, so we're still on the owner. That's the cross-object
                // case: the field name is the path FROM THE CANDIDATE to the owner
                // (e.g. "GameCharacters[0].MP" on a manager — the owner IS the find_path
                // target and holds MP as a DIRECT field at scrollFieldOffset). If the
                // drill instead navigated partway in before failing (e.g. a single-value
                // deep path whose container reallocated), we're no longer on the owner,
                // so skip the fallback rather than land on an unrelated row.
                if (!landed && Breadcrumbs.Count > 0 && Breadcrumbs[^1].Address == ownerAddr)
                    landed = ScrollToFieldByOffset(scrollFieldOffset);
                _log.Info($"LocateIn{rootLabel}: reach+container-path-drill, {path.Depth} hop(s), landed={landed} | BC={FormatBreadcrumbTrace()}");
                StatusText = (landed
                    ? $"Located via {rootLabel} — {path.Depth} hop(s) to {path.TargetName}; landed on {scrollFieldName}."
                    : $"Located via {rootLabel} — {path.Depth} hop(s) to {path.TargetName} (drill into {scrollFieldName} manually).")
                    + GWorldViaLevelNote(path) + RawPassNote(path);
                return;
            }

            // Decide the field to scroll/highlight once the display node is walked.
            if (stopAtParent)
            {
                // Highlight the pointer on the parent that leads to the target,
                // but do NOT auto-drill into it (stop before the class).
                if (path.Steps.Count > 0)
                {
                    _pendingScrollFieldOffset = path.Steps[^1].FieldOffset;
                    _pendingDrillElementIndex = -1;
                }
            }
            else
            {
                // Land on the value field inside the owning object (auto-drill
                // into a container element when the field name carried a "[N]").
                _pendingScrollFieldOffset = scrollFieldOffset;
                _pendingDrillElementIndex = ParseElementIndexSuffix(scrollFieldName ?? "");
            }

            var displayCrumb = Breadcrumbs[^1];
            var displayAddr = displayCrumb.Address;
            var result = await _dump.WalkInstanceAsync(displayAddr, arrayLimit: ArrayLimit,
                                                       previewLimit: PreviewLimit, fillGaps: FillGaps, ct: ct);
            result = await AutoFillGapsRetryAsync(result, displayAddr);
            if (RenderSuperseded(displayCrumb, "Locate")) return;
            UpdateDisplay(result);

            _log.Info($"LocateIn{rootLabel}: {(stopAtParent ? "parent" : "reach")} mode, {path.Depth} hop(s), " +
                      $"visited {path.Visited}, {path.DurationMs}ms, raw_pass={(path.RawPass.Length > 0 ? path.RawPass : "-")} " +
                      $"skipped={path.SkippedHandleHops} | BC={FormatBreadcrumbTrace()}");

            StatusText = (stopAtParent
                ? $"Located via {rootLabel} — {path.Depth} hop(s); parent of {path.TargetName} ({path.TargetClass})."
                : $"Located via {rootLabel} — {path.Depth} hop(s) to {path.TargetName} ({path.TargetClass}).")
                + GWorldViaLevelNote(path) + RawPassNote(path);
        }
        catch (Exception ex)
        {
            // Surface the exception prominently (ErrorMessage isn't bound in this
            // panel — without this a thrown locate would be invisible to the user).
            ClearDisplayedNode();
            LocateFailureMessage = $"Locate in {rootLabel} failed: {ex.Message}";
            SetError(ex);
            _log.Error($"LocateIn{rootLabel} failed for {objectAddr}", ex);
        }
        finally
        {
            IsLoading = false;
        }
    }

    /// <summary>Suffix noting a streaming/World-Partition recovery — the world→level
    /// hop was reached via ULevel::OwningWorld (a back-reference), not a forward
    /// static pointer, so the chain isn't a clean CE pointer chain.</summary>
    private static string GWorldViaLevelNote(GWorldPathResult path) =>
        path.Status == "ok_via_level"
            ? " (via the world's level list — streaming/WP actor; the world→level hop is a back-reference, not a static pointer)"
            : "";

    /// <summary>[LOCATE-PREFER-RAW-PATH] Suffix saying which path Locate chose over which: a raw path that replaced a
    /// shorter handle path, or a handle path kept because the raw search was cut short (a raw path may still exist, so
    /// the user is told the knob). A raw pass that searched the whole depth says nothing here: the Copy CE XML re-root
    /// warning already explains a handle hop.</summary>
    internal static string RawPassNote(GWorldPathResult path) => path.RawPass switch
    {
        "replaced"                => " " + Res.Format("str.LiveWalker.LocateRawReplaced", path.SkippedHandleHops),
        "aborted" or "visited_cap" => " " + Res.Get("str.LiveWalker.LocateRawCutShort"),
        _ => "",
    };

    /// <summary>Map a failed path search to an actionable status message.
    /// <paramref name="rootLabel"/> is "GWorld" (default) or "GameEngine" — it tailors
    /// the not_reachable explanation, since an engine root reaches engine-layer objects
    /// but NOT most world actors (the level-list recovery is World-root only).</summary>
    private string GWorldPathFailureStatus(GWorldPathResult path, string rootLabel = "GWorld") => path.Status switch
    {
        // not_reachable means the DEPTH-BOUNDED BFS didn't find the target within
        // `GWorldLocateDepth` hops — it only explores nodes up to that depth, NOT the
        // whole reachable graph. So the target is often
        // simply DEEPER than the current depth: raising 'Locate in GWorld depth' (and/or
        // enabling Deep, which follows container struct-element pointers the normal walk
        // skips) can make it reachable. The DLL doesn't distinguish a depth-capped miss
        // from a truly-exhausted frontier, so we suggest the depth/Deep knobs first
        // rather than claiming the object doesn't exist.
        "not_reachable"  => rootLabel == "GameEngine"
            ? $"Not reachable from GameEngine within depth {GWorldLocateDepth} — no forward chain from the engine to this object was found (searched {path.Visited:N0}). Try raising 'Locate in GWorld depth' in Options ⚙ and/or enabling 'Deep (nested containers)'. Note: an engine root reaches engine / GameInstance / LocalPlayer / subsystems best; most WORLD actors are easier via 🌍 Locate in GWorld (its level-list recovery is World-root only)."
            : $"Not reachable within depth {GWorldLocateDepth} — no forward pointer chain from GWorld to this object was found yet (searched {path.Visited:N0} objects), and it isn't in a level's actor list. It may be DEEPER than {GWorldLocateDepth} hops: raise 'Locate in GWorld depth' in Options ⚙, and/or enable 'Deep (nested containers)'. Still nothing? A streaming/World-Partition actor appears once loaded/aggro'd — or use 🔗 Related from a hit in the Instances tab, or Find Refs to find a holder.",
        "deadline"       => $"{rootLabel} path search timed out at depth {GWorldLocateDepth} (visited {path.Visited:N0}). Try a smaller depth.",
        "visited_cap"    => $"{rootLabel} path search space too large at depth {GWorldLocateDepth} (visited {path.Visited:N0}). Try a smaller depth.",
        "cancelled"      => $"{rootLabel} path search cancelled.",
        "no_gworld"      => "GWorld is not available (AOB scan found no UWorld).",
        "no_engine"      => "The live UGameEngine could not be resolved (no active engine with GameViewport / GameInstance).",
        "owner_deadline" => Res.Get("str.LiveWalker.LocateOwnerDeadline"),
        "invalid_target" => "Could not resolve the target object in GObjects.",
        _                => $"No {rootLabel} path found ({path.Status}).",
    };

    /// <summary>"Locate in GameEngine": the same forward path search as
    /// <see cref="LocateInGWorldAsync"/> but rooted at the live UGameEngine instead of
    /// GWorld. Reaches engine-layer objects (GameInstance / LocalPlayer / engine
    /// subsystems) the GWorld graph never touches — but is NOT a superset: an engine
    /// root sits one hop above the world, so streaming / World-Partition actors
    /// (recovered for a World root via ULevel::OwningWorld) are typically
    /// not_reachable from here.</summary>
    public Task LocateInGameEngineAsync(string? objectAddr, int scrollFieldOffset,
                                        string? scrollFieldName, bool stopAtParent,
                                        CancellationToken ct = default)
        => LocateInGWorldAsync(objectAddr, scrollFieldOffset, scrollFieldName, stopAtParent,
                               ct, rootKind: "engine");

    /// <summary>"Locate in GameEngine" for a container-match value — the engine-rooted
    /// counterpart of <see cref="LocateContainerInGWorldAsync"/>.</summary>
    public Task LocateContainerInGameEngineAsync(ContainerMatch match, CancellationToken ct = default)
        => LocateContainerInGWorldAsync(match, ct, rootKind: "engine");

    /// <summary>
    /// Replace the breadcrumb spine with the GWorld→target path: a GWorld root
    /// node + one node per hop. <paramref name="stopAtParent"/> drops the final
    /// (target) node so the view lands on the parent pointer.
    /// </summary>
    private void BuildBreadcrumbSpineFromPath(GWorldPathResult path, string objectAddr, bool stopAtParent,
                                              string rootKind = "gworld")
    {
        int stepCount = path.Steps.Count;
        int includedSteps = stopAtParent ? Math.Max(0, stepCount - 1) : stepCount;

        Breadcrumbs.Clear();
        References.Clear();
        HasReferences = false;
        ClearOwnedObjects();

        // The root crumb's FieldName is the re-resolution ANCHOR marker, not a real
        // field: "GWorld" (live UWorld) vs "GameEngine" (live UGameEngine). It MUST
        // reflect the BFS root so a bookmark saved from this spine re-resolves against
        // the right anchor after a game restart (see TryReresolveBookmarkSpineAsync) —
        // an engine-rooted spine mislabeled "GWorld" would re-walk the wrong object and
        // fall back to stale addresses. Label keeps the human-facing root name.
        bool engineRoot = rootKind == "engine";
        Breadcrumbs.Add(new BreadcrumbItem
        {
            Address = !string.IsNullOrEmpty(path.RootAddr) ? path.RootAddr : objectAddr,
            Label = !string.IsNullOrEmpty(path.RootName) ? path.RootName : (engineRoot ? "GameEngine" : "GWorld"),
            IsPointerDeref = true,
            FieldOffset = 0,
            FieldName = engineRoot ? "GameEngine" : "GWorld",
        });

        for (int i = 0; i < includedSteps; i++)
            foreach (var bc in PathStepToBreadcrumbs(path.Steps[i]))
                Breadcrumbs.Add(bc);
    }

    /// <summary>
    /// Convert one GWorld-path hop into the breadcrumb level(s) it represents.
    ///
    /// A container element hop crosses TWO dereferences — deref the container field
    /// (the <c>TArray::Data</c> / <c>TSparseArray::Data</c> pointer sits at
    /// <c>field+0</c>), then deref the element pointer at its computed offset within
    /// that buffer — but the DLL path collapses both into ONE hop (FieldOffset =
    /// container field, ElementIndex = the element). Emitting it as a single
    /// breadcrumb makes the CE chain stop at the Data buffer and apply the next
    /// field's offset to IT instead of to the element's target object (wrong
    /// addresses for everything below). So such a hop is split into TWO crumbs — a
    /// container crumb (deref Data) + an element crumb (deref the element pointer) —
    /// matching what manual navigation produces.
    ///
    /// Element geometry: object/class arrays use the implicit 8-byte <c>UObject*</c>
    /// stride; Map/Set hops carry their element stride + the map value's within-pair
    /// offset on the step (<see cref="GWorldPathStep.ElemStride"/> /
    /// <see cref="GWorldPathStep.ElemValueOffset"/>) so the element offset is
    /// <c>ElementIndex*stride + valueOffset</c>. We only split when the stride is
    /// known; struct arrays and other inner types keep the single crumb.
    /// </summary>
    internal static IReadOnlyList<BreadcrumbItem> PathStepToBreadcrumbs(GWorldPathStep s)
    {
        var label = !string.IsNullOrEmpty(s.ToName) ? s.ToName
                  : (!string.IsNullOrEmpty(s.FieldName) ? s.FieldName : "(node)");

        // Synthetic back-reference hops from the streaming/World-Partition recovery
        // (Aura::RecoverViaWorldLevel). Neither is a forward static pointer, so both
        // are plain navigation anchors (navigate by Address) — NOT pointer derefs.
        // Marking them non-deref keeps CE export from fabricating an offset for a hop
        // that has none.
        //   WorldLevel — world → level, reached via ULevel::OwningWorld.
        //   LevelActor — level → actor, reached via the actor's Outer. Synthetic for
        //                the same reason: ULevel::Actors carries no UPROPERTY, so
        //                there is no reflected offset OR element index to publish,
        //                and an array lookup to produce them would make this whole
        //                recovery unreachable.
        if (s.FieldType == "WorldLevel" || s.FieldType == "LevelActor")
        {
            return new[]
            {
                new BreadcrumbItem
                {
                    Address = s.To,
                    Label = label,
                    FieldOffset = -1,
                    FieldName = s.FieldType == "LevelActor" ? "(level actor)" : "(world level)",
                    IsPointerDeref = false,
                },
            };
        }

        // [CEXML-HANDLE-HOP] A hop through a weak pointer or delegate binding: the DLL marks it, and its type shows
        // it unless the handle sits inside a struct element. One crumb, never split -- exports re-root at it, so a
        // container crumb above it would be dropped anyway -- and its FieldOffset stays the real field's.
        if (s.ViaHandle || CeXmlExportService.IsHandleSlotType(s.FieldType)
            || CeXmlExportService.IsHandleSlotType(s.InnerType))
        {
            return new[]
            {
                new BreadcrumbItem
                {
                    Address = s.To,
                    Label = s.ElementIndex >= 0 ? $"{label}[{s.ElementIndex}]" : label,
                    FieldOffset = s.FieldOffset,
                    FieldName = s.FieldName,
                    TargetClassName = s.ToClass,
                    IsPointerDeref = true,
                    IsHandleHop = true,
                },
            };
        }

        // Resolve the element stride + within-element pointer offset for splittable
        // container hops. Object/class arrays are the hardcoded 8-byte pointer slot
        // (independent of the path step). Map/Set and interface arrays (FScriptInterface,
        // 16-byte slot, ptr at elem+0) carry their stride on the step.
        int splitStride = 0, splitValueOffset = 0;
        if (s.ElementIndex >= 0 && s.FieldType == "ArrayProperty"
            && (s.InnerType == "ObjectProperty" || s.InnerType == "ClassProperty"))
        {
            splitStride = 8;            // ObjectProperty stride = 8 (pointer)
            splitValueOffset = 0;
        }
        else if (s.ElementIndex >= 0 && s.ElemStride > 0
                 && (s.FieldType == "MapProperty" || s.FieldType == "SetProperty"
                     || (s.FieldType == "ArrayProperty"
                         && (s.InnerType == "InterfaceProperty" || s.InnerType == "StructProperty"))))
        {
            splitStride = s.ElemStride;
            // Within-element offset of the followed pointer: map value within-pair
            // offset; for a deep StructProperty element it's the object pointer's
            // offset within the struct element (Aura deep BFS); 0 for set / map
            // key / interface.
            splitValueOffset = s.ElemValueOffset;
        }

        if (splitStride > 0)
        {
            // The container label drops the Map ".Key"/".Value" suffix so it names
            // the real field — and so Back-nav re-hydration (which matches the crumb
            // against a fresh parent walk by FieldName+FieldOffset) finds it.
            string baseName = StripContainerKeyValueSuffix(s.FieldName);
            string kvHint = s.FieldName.EndsWith(".Key", StringComparison.Ordinal) ? ".Key"
                          : s.FieldName.EndsWith(".Value", StringComparison.Ordinal) ? ".Value" : "";
            return new[]
            {
                // Level 1 — the container field: deref the Data pointer (at field+0).
                // Flagged as a container view so CleanBreadcrumbs skips it as a cycle
                // endpoint (it shares the parent object's resolved region).
                // ContainerField stays null (path-derived); Back-nav re-hydrates it
                // via a live parent walk.
                new BreadcrumbItem
                {
                    Address = !string.IsNullOrEmpty(s.From) ? s.From : s.To,
                    Label = !string.IsNullOrEmpty(baseName) ? baseName : "(container)",
                    FieldOffset = s.FieldOffset,
                    FieldName = baseName,
                    IsContainerView = true,
                },
                // Level 2 — the element pointer at index*stride (+ value offset).
                new BreadcrumbItem
                {
                    Address = s.To,
                    Label = $"[{s.ElementIndex}]{kvHint}",
                    FieldOffset = s.ElementIndex * splitStride + splitValueOffset,
                    FieldName = $"[{s.ElementIndex}]{kvHint}",
                    TargetClassName = s.ToClass,
                    IsPointerDeref = true,
                },
            };
        }

        if (s.ElementIndex >= 0) label += $"[{s.ElementIndex}]";
        return new[]
        {
            new BreadcrumbItem
            {
                Address = s.To,
                Label = label,
                FieldOffset = s.FieldOffset,
                FieldName = s.FieldName,
                TargetClassName = s.ToClass,
                IsPointerDeref = true,  // every edge we followed is a pointer deref
            },
        };
    }

    /// <summary>Drop a Map step's trailing ".Key"/".Value" suffix so the container
    /// crumb names the underlying TMap field (used for Back-nav re-hydration match).</summary>
    private static string StripContainerKeyValueSuffix(string fieldName)
    {
        if (fieldName.EndsWith(".Key", StringComparison.Ordinal)
            || fieldName.EndsWith(".Value", StringComparison.Ordinal))
        {
            int dot = fieldName.LastIndexOf('.');
            if (dot > 0) return fieldName[..dot];
        }
        return fieldName;
    }

    /// <summary>
    /// "Locate in GWorld" for a container-match value (Instance Finder by-address).
    /// Reaches the owning object via the shortest GWorld path, then drills the
    /// full container chain — outermost container → element [N] → (nested
    /// container → element → …) — to land ON the value, even when it lives in a
    /// deeply-nested, separately-allocated container (the deep-scan case). The
    /// single-shot <c>_pendingScroll*</c> path can't chain multiple container
    /// levels, so the drill is an explicit awaited sequence.
    /// </summary>
    public async Task LocateContainerInGWorldAsync(ContainerMatch match, CancellationToken ct = default,
                                                   string rootKind = "gworld")
    {
        if (match == null || string.IsNullOrEmpty(match.OwnerAddress)) return;
        string rootLabel = rootKind == "engine" ? "GameEngine" : "GWorld";
        LocateFailureTitle = $"Locate in {rootLabel} failed";
        try
        {
            ClearStatus();
            IsLoading = true;
            StopAutoRefreshTimer();
            _replacedSpine = null;   // Locate re-spines the SAME object — see _replacedSpine
            IsBookmarkSaveMode = false;

            var path = await _dump.FindPathFromGWorldAsync(match.OwnerAddress, match.OwnerAddress,
                                                           GWorldLocateDepth, ct, rootKind,
                                                           GWorldLocateDeep, GWorldLocateDeep ? kGWorldDeepContainerDepth : 1);
            if (!path.Found)
            {
                if (path.Status == "cancelled")
                {
                    StatusText = GWorldPathFailureStatus(path, rootLabel);
                    return;
                }
                ClearDisplayedNode();
                LocateFailureMessage = GWorldPathFailureStatus(path, rootLabel);
                return;
            }

            BuildBreadcrumbSpineFromPath(path, match.OwnerAddress, stopAtParent: false, rootKind);

            // Explicit awaited drill — clear the single-shot pending state.
            _pendingScrollFieldOffset = null;
            _pendingScrollFieldName = null;
            _pendingDrillElementIndex = -1;

            var ownerCrumb = Breadcrumbs[^1];
            var ownerAddr = ownerCrumb.Address;
            var ownerResult = await _dump.WalkInstanceAsync(ownerAddr, arrayLimit: ArrayLimit,
                                                            previewLimit: PreviewLimit, fillGaps: FillGaps, ct: ct);
            ownerResult = await AutoFillGapsRetryAsync(ownerResult, ownerAddr);
            if (RenderSuperseded(ownerCrumb, "LocateContainer")) return;
            UpdateDisplay(ownerResult);   // land on owner

            int totalHops = 1 + match.NestedChain.Count;
            int drilled = await DrillContainerChainAsync(match);

            _log.Info($"LocateContainerIn{rootLabel}: {path.Depth} hop(s) to {match.OwnerName}, " +
                      $"drilled {drilled}/{totalHops} container level(s), {path.DurationMs}ms | BC={FormatBreadcrumbTrace()}");
            StatusText = drilled >= totalHops
                ? $"Located via {rootLabel} — {path.Depth} hop(s); landed on {match.DisplayPath}."
                : $"Located via {rootLabel} — {path.Depth} hop(s) to {match.OwnerName}; drilled {drilled}/{totalHops} level(s). " +
                  $"Continue manually: {match.DisplayPath}.";
        }
        catch (Exception ex)
        {
            ClearDisplayedNode();
            LocateFailureMessage = $"Locate in {rootLabel} failed: {ex.Message}";
            SetError(ex);
            _log.Error($"LocateContainerIn{rootLabel} failed for {match.OwnerAddress}", ex);
        }
        finally
        {
            IsLoading = false;
        }
    }

    /// <summary>
    /// Flatten a container match into the ordered drill path, outermost-first:
    /// the match's own (outermost) container hop followed by each nested-chain
    /// hop. Each entry is (container field dotted-name, element index, intra
    /// offset). The last entry is the deepest hop whose intra-offset locates the
    /// value. Pure — unit-tested.
    /// </summary>
    internal static List<(string fieldName, int elementIndex, int intraOffset)> BuildContainerDrillPath(ContainerMatch match)
    {
        var hops = new List<(string fieldName, int elementIndex, int intraOffset)>
        {
            (match.FieldName, match.ElementIndex, match.IntraOffset),
        };
        foreach (var h in match.NestedChain)
            hops.Add((h.FieldName, h.ElementIndex, h.IntraOffset));
        return hops;
    }

    private static bool IsMapContainer(LiveFieldValue f) => f.MapCount > 0 && !string.IsNullOrEmpty(f.MapKeyType);

    /// <summary>
    /// Drill the container chain of <paramref name="match"/> hop-by-hop from the
    /// currently-displayed owning object, landing on the value. Each hop:
    /// navigate any intermediate DIRECT struct segments (dotted name) → drill the
    /// container → select element [N]; nested hops then drill INTO the struct
    /// element to continue. The deepest hop scrolls to the value (a field of the
    /// struct element at its intra-offset, or the leaf element itself). Returns
    /// the number of hops drilled; stops early (and reports) if a hop can't be
    /// matched in the live view.
    /// </summary>
    private async Task<int> DrillContainerChainAsync(ContainerMatch match)
    {
        var hops = BuildContainerDrillPath(match);

        int drilled = 0;
        for (int hi = 0; hi < hops.Count; hi++)
        {
            var (fieldName, elementIndex, intraOffset) = hops[hi];
            bool isLast = hi == hops.Count - 1;
            bool onKey = hi == 0 ? match.OnMapKey : match.NestedChain[hi - 1].OnMapKey;

            // Navigate leading DIRECT-struct segments (e.g. "MsTuneData" in
            // "MsTuneData.MsTunes"); the last segment is the container itself.
            var segments = fieldName.Split('.');
            for (int s = 0; s < segments.Length - 1; s++)
            {
                ShowFixedElement(f => f.Name == segments[s]);
                var structField = Fields.FirstOrDefault(f => f.Name == segments[s] && f.IsStructNavigation);
                if (structField == null) return drilled;   // can't continue
                await NavigateToFieldAsync(structField);
            }

            var containerName = segments[^1];
            ShowFixedElement(f => f.Name == containerName);
            var containerField = Fields.FirstOrDefault(f => f.Name == containerName && f.IsContainerNavigable);
            if (containerField == null) return drilled;
            await NavigateToContainerAsync(containerField);   // → element view

            var elemRow = Fields.FirstOrDefault(f =>
                f.Name == $"[{elementIndex}]" ||
                f.Name.StartsWith($"[{elementIndex}] ", StringComparison.Ordinal));
            if (elemRow == null) return drilled;

            // [MAP-SIDE-IN-DRILL-2026-12-23] A map's row opens its value, so a hit in the key stops at the row.
            if (onKey)
            {
                SelectedField = elemRow;
                ScrollToFieldRequested?.Invoke(elemRow.Name);
                return isLast ? drilled + 1 : drilled;
            }

            if (!isLast)
            {
                // Must descend into the struct element to reach the next hop.
                if (!elemRow.IsStructNavigation) return drilled;
                await NavigateToFieldAsync(elemRow);
                drilled++;
                continue;
            }

            // Deepest hop — land on the value.
            if (elemRow.IsStructNavigation)
            {
                // Value is a field INSIDE the struct element. The DLL counts from the start of the element, which
                // for a map is the pair; the rows count from the start of the struct.
                int structAt = IsMapContainer(containerField) ? ContainerGeometry.MapValueOffsetOf(containerField) : 0;
                await NavigateToFieldAsync(elemRow);
                _pendingDrillElementIndex = -1;   // the value is a row of the element, whatever was to be opened before
                if (!ScrollToFieldByOffset(intraOffset - structAt)) return drilled;
            }
            else
            {
                // The element itself is the value (leaf element, e.g. TArray<int>).
                SelectedField = elemRow;
                ScrollToFieldRequested?.Invoke(elemRow.Name);
            }
            drilled++;
        }
        return drilled;
    }

    /// <summary>
    /// Extract a trailing "[N]" container-element index from a Value Search
    /// field display name (e.g. "Cargo[3]" or "Augments.Value[2]"). Returns
    /// -1 for a direct field with no element suffix, an empty/negative
    /// bracket, or a non-leaf path like "Cargo[3].ItemId" (not a drillable
    /// element row).
    /// </summary>
    internal static int ParseElementIndexSuffix(string fieldName)
    {
        if (string.IsNullOrEmpty(fieldName) || fieldName[^1] != ']') return -1;
        int open = fieldName.LastIndexOf('[');
        if (open < 0 || open >= fieldName.Length - 2) return -1;  // no '[' or "[]"
        var inner = fieldName.Substring(open + 1, fieldName.Length - open - 2);
        return int.TryParse(inner, out var idx) && idx >= 0 ? idx : -1;
    }

    /// <summary>
    /// Resolve the field row a byte-offset scroll hint should land on: the field
    /// at <paramref name="wantOffset"/> exactly, or — when none exists because the
    /// leaf lives inside a nested struct (a GAS <c>FGameplayAttributeData.CurrentValue</c>
    /// at owner+0x120 sits inside the <c>CurrentHealth</c> StructProperty at 0x118) —
    /// the containing top-level field, i.e. the one with the largest offset ≤ the
    /// leaf offset. Returns null only when no field is at or before the offset.
    /// Pure / static so the contract is unit-testable without a populated grid.
    /// </summary>
    internal static LiveFieldValue? FindFieldByOffsetOrContaining(
        IReadOnlyList<LiveFieldValue> fields, int wantOffset)
    {
        LiveFieldValue? exact = null, containing = null;
        foreach (var f in fields)
        {
            if (f.Offset == wantOffset) { exact = f; break; }
            if (f.Offset <= wantOffset && (containing == null || f.Offset > containing.Offset))
                containing = f;
        }
        return exact ?? containing;
    }

    /// <summary>
    /// Select + scroll the currently-displayed field list to the row at
    /// <paramref name="wantOffset"/> (exact, else the containing top-level field
    /// via <see cref="FindFieldByOffsetOrContaining"/>). Returns false when no row
    /// is at or before the offset. Shared by the UpdateDisplay scroll hint and the
    /// Locate-in-GWorld container-drill fallback.
    /// </summary>
    private bool ScrollToFieldByOffset(int wantOffset)
    {
        // Past the first value of a fixed array: the array's row starts before it, and so do its neighbours, but the
        // bytes are one of its values'.
        var hit = ShowFixedElement(f => f.Offset <= wantOffset && wantOffset < f.Offset + f.Size, pastFirstOnly: true);
        // One the Array Limit left out has no row: its array's is where to raise the limit, and it was not landed on.
        if (hit == null && Fields.FirstOrDefault(f => f.IsFixedArray && wantOffset < f.Offset + f.FixedCount * f.Size
                && wantOffset >= f.Offset + (f.FixedElements?.Count ?? 0) * f.Size) is { } cutArray)
        {
            _pendingDrillElementIndex = -1;
            SelectedField = cutArray;
            ScrollToFieldRequested?.Invoke(cutArray.Name);
            return false;
        }
        hit ??= FindFieldByOffsetOrContaining(Fields, wantOffset);
        if (hit == null)
        {
            _log.Info($"ScrollToFieldByOffset: offset 0x{wantOffset:X} not found among top-level fields");
            _pendingDrillElementIndex = -1;
            return false;
        }
        SelectedField = hit;
        ScrollToFieldRequested?.Invoke(hit.Name);
        _log.Info($"ScrollToFieldByOffset: offset 0x{wantOffset:X} -> field '{hit.Name}' @0x{hit.Offset:X}");
        TryDrillIntoMatchedContainer(hit);
        return true;
    }

    /// <summary>
    /// Parse a Value Search / SPC candidate display name into an ordered drill
    /// path of segments, each either a DIRECT struct field ("Name", index -1) or
    /// a CONTAINER element ("Name", index N from "Name[N]"). Returns true only
    /// when the path contains at least one "[N]" element (so it needs container
    /// drilling); a plain field ("Health"), an empty/malformed name, or a bracket
    /// not at a segment's end returns false so the caller falls back to the
    /// single-offset scroll. Handles arbitrary depth, e.g.
    /// "SaveSlotList[0].MsTuneData.MsTunes[0].WeaponTuneList[0].Tunes[2]". Pure —
    /// unit-tested. Generalises the former single-"[N]" struct-array parser.
    /// </summary>
    internal static bool TryParseContainerPath(string? fieldName,
                                               out List<(string name, int index)> segments,
                                               bool requireIndex = true)
    {
        segments = new List<(string name, int index)>();
        if (string.IsNullOrEmpty(fieldName)) return false;

        bool hasIndex = false;
        foreach (var raw in fieldName.Split('.'))
        {
            if (raw.Length == 0) return false;                 // empty segment — malformed
            if (raw[^1] == ']')
            {
                int open = raw.LastIndexOf('[');
                if (open <= 0) return false;                   // "]" with no name before "["
                var idxStr = raw.Substring(open + 1, raw.Length - open - 2);
                if (!int.TryParse(idxStr, out var idx) || idx < 0) return false;  // "[]"/"[-1]"/non-numeric
                segments.Add((raw.Substring(0, open), idx));
                hasIndex = true;
            }
            else if (raw.IndexOf('[') >= 0)
            {
                return false;                                   // bracket not at the end — unexpected
            }
            else
            {
                segments.Add((raw, -1));
            }
        }
        // A container path (has a "[N]") always qualifies. With requireIndex=false a
        // pure nested-struct path (≥2 dotted segments, e.g.
        // "CameraCachePrivate.POV.Location") also qualifies — DrillDisplayPathAsync
        // walks struct segments via its index<0 branch the same way. The default
        // (requireIndex=true) preserves the container-only contract (a bare or
        // dotted no-index field is rejected → caller uses the byte-offset scroll).
        return hasIndex || (!requireIndex && segments.Count >= 2);
    }

    /// <summary>
    /// From the currently-displayed owning object, drill an arbitrary-depth
    /// display path (parsed by <see cref="TryParseContainerPath"/>) to land ON the
    /// value. Each segment is either a direct struct field (descend by name) or a
    /// container element "Name[N]" (drill the container by name → select element
    /// [N]; if not the last segment, descend into the struct element to continue).
    /// The final segment is selected/scrolled to. Returns true on a full landing.
    /// Generalises the single-level struct-array drill to multi-"[N]" paths so
    /// deep Value Search / SPC candidates reach exactly — parity with the Instance
    /// Finder structured-chain drill (<see cref="DrillContainerChainAsync"/>).
    /// </summary>
    private async Task<bool> DrillDisplayPathAsync(List<(string name, int index)> segments)
    {
        for (int i = 0; i < segments.Count; i++)
        {
            var (name, index) = segments[i];
            // [FIXED-ARRAY-PAST-FIRST-2026-12-23] "Stats[2]" of a fixed array is a row of this object, not an element of
            // a container to open; one the Array Limit left out has no row, and its array's is where to raise it.
            if (index >= 0 && Fields.FirstOrDefault(f => f.Name == name && f.IsFixedArray) is { } fixedArray)
            {
                var valueName = $"{name}[{index}]";
                if (ShowFixedElement(f => f.Name == valueName) == null)
                {
                    SelectedField = fixedArray;
                    ScrollToFieldRequested?.Invoke(fixedArray.Name);
                    return false;
                }
                (name, index) = (valueName, -1);
            }
            else
            {
                ShowFixedElement(f => f.Name == name);   // "Bags[1]" of "Bags[1][3]"
            }
            // [MAP-SIDE-IN-DRILL-2026-12-23] A map's element is written with the side it is on: "Stock.Value[2]".
            bool onKey = false;
            if (index < 0 && i + 1 < segments.Count && segments[i + 1] is { index: >= 0, name: "Key" or "Value" } side
                && Fields.Any(f => f.Name == name && f.IsContainerNavigable && IsMapContainer(f)))
            {
                index = side.index;
                onKey = side.name == "Key";
                i++;
            }
            bool isLast = i == segments.Count - 1;

            if (index >= 0)
            {
                // Container element: drill the container (by name) then select [N].
                var containerField = Fields.FirstOrDefault(f => f.Name == name && f.IsContainerNavigable);
                if (containerField == null) return false;
                await NavigateToContainerAsync(containerField);

                var elemRow = Fields.FirstOrDefault(f =>
                    f.Name == $"[{index}]" ||
                    f.Name.StartsWith($"[{index}] ", StringComparison.Ordinal));
                if (elemRow == null) return false;

                if (isLast || onKey)
                {
                    // The element itself is the value (leaf element, e.g. TArray<int>); or the value is in a map's
                    // key, and a map's row opens its value.
                    SelectedField = elemRow;
                    ScrollToFieldRequested?.Invoke(elemRow.Name);
                    return true;
                }
                // Descend into the struct element to reach the next segment.
                if (!elemRow.IsStructNavigation) return false;
                await NavigateToFieldAsync(elemRow);
            }
            else
            {
                // Direct struct field.
                if (isLast)
                {
                    var leaf = Fields.FirstOrDefault(f => f.Name == name);
                    if (leaf == null) return false;
                    SelectedField = leaf;
                    ScrollToFieldRequested?.Invoke(leaf.Name);
                    return true;
                }
                var structField = Fields.FirstOrDefault(f => f.Name == name && f.IsStructNavigation);
                if (structField == null) return false;
                await NavigateToFieldAsync(structField);
            }
        }
        return true;   // unreachable for a non-empty path (last segment always returns)
    }

    [RelayCommand]
    private void SaveBookmarkToSlot(BookmarkSlot? slot)
    {
        IsBookmarkSaveMode = false;
        if (slot == null || Breadcrumbs.Count == 0 || string.IsNullOrEmpty(CurrentAddress)) return;
        // [A4-NAV-BACKFIRST-GRAFT] The address, class, selection and anchor below describe the
        // RENDERED level; the spine may already be the next one's.
        if (RefuseWhileGridBehindSpine("Bookmark")) return;

        slot.SavedBreadcrumbs = Breadcrumbs.ToList();
        slot.SavedAddress = CurrentAddress;
        slot.SavedObjectName = CurrentObjectName;
        slot.SavedClassName = CurrentClassName;
        slot.SavedClassAddr = _currentClassAddr;
        slot.SavedCachedWorld = _cachedWorld;

        // Capture the selected rows (one or many) so loading re-selects them.
        // Prefer the multi-select snapshot; fall back to the single SelectedField
        // anchor (set when a row is clicked without a grid SelectionChanged sync).
        slot.SavedSelectedFields = _selectedFieldsSnapshot
            .Select(f => new BookmarkFieldRef(f.Name, f.Offset))
            .ToList();
        if (slot.SavedSelectedFields.Count == 0 && SelectedField != null)
            slot.SavedSelectedFields.Add(new BookmarkFieldRef(SelectedField.Name, SelectedField.Offset));

        // Capture the scroll anchor (topmost visible row; View fills this in synchronously).
        var anchor = new ViewAnchorRef();
        CaptureViewAnchor?.Invoke(anchor);
        slot.SavedTopRow = anchor.TopRow;

        // Truncate label for button display
        var label = !string.IsNullOrEmpty(CurrentObjectName) ? CurrentObjectName : CurrentClassName;
        if (label.Length > 14) label = label[..14] + "..";
        slot.Label = label;
        slot.IsOccupied = true;
        // [P8-BOOKMARK-TIP] ...which raises TooltipText only on a CHANGE. A re-save into an occupied slot is true -> true,
        // so the hover would keep the previous target while a click goes to this one. Refresh it explicitly.
        slot.RefreshTooltip();

        StatusText = $"Bookmark {slot.DisplayNumber} saved";
        var topName = slot.SavedTopRow?.Name ?? "-";
        _log.Info($"Bookmark saved slot={slot.SlotIndex} addr={CurrentAddress} name={CurrentObjectName} sel={slot.SavedSelectedFields.Count} top={topName}");

        PersistBookmarks();
    }

    [RelayCommand]
    private void ToggleBookmarkSaveMode()
    {
        if (Breadcrumbs.Count == 0 || string.IsNullOrEmpty(CurrentAddress))
            return;
        IsBookmarkSaveMode = !IsBookmarkSaveMode;
    }

    [RelayCommand]
    private void CancelBookmarkSave()
    {
        IsBookmarkSaveMode = false;
    }

    [RelayCommand]
    private async Task LoadBookmarkAsync(BookmarkSlot? slot)
    {
        if (slot == null) return;

        // If in save mode, redirect to save instead of loading
        if (IsBookmarkSaveMode)
        {
            SaveBookmarkToSlot(slot);
            return;
        }

        if (!slot.IsOccupied) return;

        // Loading a bookmark jumps to different data — drop the field filter.
        ClearFieldSearchForNavigation();

        try
        {
            ClearStatus();
            IsLoading = true;
            StopAutoRefreshTimer();

            // Save current state for Back-after-bookmark. Shares the re-root slot with
            // NavigateToAddressAsync — a bookmark load and an address re-root replace
            // the spine the same way, so they get the same one Back out of it.
            var replacedBefore = _replacedSpine;
            CaptureReplacedSpine();
            var replacedHere = _replacedSpine;
            var crumbAtClick = CurrentCrumb;

            // Restore breadcrumbs. A persisted bookmark's saved addresses go stale
            // after a game RESTART — ASLR re-randomizes every pointer, so the saved
            // leaf address (and each intermediate hop) is dead. The spine's FIELD
            // identity (name + offset + deref/container kind) is stable, though, so
            // first try to RE-RESOLVE it from a live anchor (GWorld / GameEngine) down,
            // reconstructing fresh addresses — that's what makes a bookmark survive a
            // restart. On any failure (no live root / a hop no longer matches) fall back
            // to the saved addresses: still valid within the same game process, and
            // honestly reported as stale otherwise.
            var resolvedSpine = await TryReresolveBookmarkSpineAsync(slot.SavedBreadcrumbs);
            if (!ReferenceEquals(CurrentCrumb, crumbAtClick))
            {
                // [REVIEW-3853-2027-01-01] The user went elsewhere while the spine was looked up, and that is the view
                // they want. The Back this load prepared goes with it, unless the other navigation set its own.
                if (ReferenceEquals(_replacedSpine, replacedHere)) _replacedSpine = replacedBefore;
                _log.Info($"NAV✕Bookmark discarded: the spine moved during the look-up | BC={FormatBreadcrumbTrace()}");
                return;
            }
            Breadcrumbs.Clear();
            if (resolvedSpine is { } live)
            {
                foreach (var bc in live.Spine) Breadcrumbs.Add(bc);
                _cachedWorld = live.World;   // null for a root that is not GWorld
            }
            else
            {
                foreach (var bc in slot.SavedBreadcrumbs)
                    Breadcrumbs.Add(bc);
                _cachedWorld = slot.SavedCachedWorld;
            }

            // Re-display the saved view. Branches are mutually exclusive and all
            // rebuild Fields, so selection + scroll restore happens once at the end.
            // restoredFully = false marks a STALE persisted bookmark (address no longer
            // resolves to the saved object) so we skip applying its now-meaningless
            // selection/scroll and tell the user instead of showing wrong data.
            var lastBc = Breadcrumbs.LastOrDefault();
            bool restoredFully = true;
            bool dataTableGone = false;   // [W4-BOOKMARK-DT] say what failed, not "the game may have restarted"

            // [LEAD-BOOKMARK-DT-ROWVIEW-NOT-LAST] A row view ABOVE the last crumb (the bookmark sits on a row's struct
            // drilled from it) comes back from the file rowless too, and Back into it would have no rows to show. Its
            // rows are re-walked here, accepted only when the table names the row struct the next crumb was drilled into.
            for (int i = 0; lastBc != null && i + 1 < Breadcrumbs.Count; i++)
            {
                var c = Breadcrumbs[i];
                if (!c.IsDataTableView || c.DataTableData != null) continue;
                var dt = await TryRewalkDataTableAboveRowAsync(c, Breadcrumbs[i + 1]);
                if (RenderSuperseded(lastBc, "Bookmark")) return;
                if (dt != null)
                {
                    Breadcrumbs[i] = WithDataTableRows(c, dt);   // the in-session shape
                }
                else
                {
                    restoredFully = false;
                    dataTableGone = true;
                }
            }

            if (lastBc != null)
            {
                if (lastBc.IsDataTableView && lastBc.DataTableData == null)
                {
                    // [W4-BOOKMARK-DT] A DataTable row view restored from the bookmark FILE: its rows are
                    // live-only (never persisted), so re-walk them at the saved address. That address is
                    // only valid in the same game process, so two guards make the walk safe: the DLL refuses
                    // an address that is not a DataTable (Ubel::WalkDataTableRows), and the row struct must be
                    // the one saved -- a different table now at that address is reported, not shown.
                    var dt = await TryRewalkBookmarkedDataTableAsync(lastBc, slot.SavedClassName);
                    if (RenderSuperseded(lastBc, "Bookmark")) return;
                    if (dt != null)
                    {
                        Breadcrumbs[^1] = WithDataTableRows(lastBc, dt);   // the in-session shape
                        PopulateDataTableRowFields(dt);
                    }
                    else
                    {
                        restoredFully = false;
                        dataTableGone = true;
                    }
                }
                else if (lastBc.IsContainerView && lastBc.ContainerField != null)
                {
                    RepopulateContainerView(lastBc.ContainerField, lastBc);
                    StartReentryRecheck(lastBc);   // [LEAD-LW-BACK-CACHED-ELEMENTS]
                }
                else if (lastBc.IsContainerView && lastBc.ContainerField == null
                         && await TryRepopulateSyntheticContainerAsync(lastBc))
                {
                    // Path-synthetic container crumb (no live ContainerField): re-hydrated
                    // from a live parent walk inside the condition — mirrors the 3 Back-nav
                    // dispatch sites so a bookmark saved on such a view restores the array
                    // element view, not the parent object grid. Falls through to the walk
                    // below when no live match (graceful degradation).
                }
                else if (lastBc.FieldName == "GWorld")
                {
                    // GWorld actor-list root. A persisted bookmark carries no cached world,
                    // so re-walk it fresh — GWorld is a stable singleton, so this restores
                    // correctly even after a game restart. An in-session bookmark reuses the
                    // cached walk.
                    _cachedWorld ??= await _dump.WalkWorldAsync(Constants.WorldWalkMaxDepth);
                    if (RenderSuperseded(lastBc, "Bookmark")) return;
                    PopulateFromWorld(_cachedWorld);
                }
                else
                {
                    var classAddr = string.IsNullOrEmpty(lastBc.ClassAddr) ? null : lastBc.ClassAddr;
                    var result = await _dump.WalkInstanceAsync(
                        lastBc.Address, classAddr,
                        arrayLimit: ArrayLimit, previewLimit: PreviewLimit, fillGaps: FillGaps);
                    result = await AutoFillGapsRetryAsync(result, lastBc.Address, classAddr);
                    if (RenderSuperseded(lastBc, "Bookmark")) return;
                    UpdateDisplay(result);

                    // Staleness guard (safety net): spine re-resolution above normally
                    // makes a restart land on the right object, but when it fell back to
                    // the saved addresses (re-anchor failed) those may be dead after a
                    // restart and the walk lands on garbage / a different object. Detect
                    // via a class-name mismatch and degrade honestly (keep the bookmark,
                    // drop the now-meaningless selection).
                    if (!string.IsNullOrEmpty(slot.SavedClassName)
                        && !string.Equals(CurrentClassName, slot.SavedClassName, StringComparison.OrdinalIgnoreCase))
                    {
                        restoredFully = false;
                    }
                    // [LEAD-BOOKMARK-SAMECLASS-RECYCLE] On the SAVED address the class alone passes another instance of
                    // it that took the address (a new launch, or the saved object freed); its name does not. A spine
                    // re-walked from the live root found its object by path, where a spawned name may have changed.
                    else if (resolvedSpine == null && !string.IsNullOrEmpty(slot.SavedObjectName))
                    {
                        bool same = await SavedLeafIsStillTheSameAsync(lastBc, slot.SavedObjectName);
                        if (RenderSuperseded(lastBc, "Bookmark")) return;
                        if (!same) restoredFully = false;
                    }
                }
            }

            if (restoredFully)
            {
                // Re-select the rows the user had selected + restore the scroll position.
                var selected = slot.SavedSelectedFields;
                var topRow = slot.SavedTopRow;
                if (Breadcrumbs.LastOrDefault() is { IsDataTableView: true })
                {
                    selected = selected.Select(DataTableRowNow).ToList();
                    topRow = topRow == null ? null : DataTableRowNow(topRow);
                }
                ShowFixedElementsOf(selected, topRow);
                RestoreBookmarkView?.Invoke(selected, topRow, null);
                StatusText = $"Bookmark {slot.DisplayNumber} loaded";
            }
            else
            {
                StatusText = dataTableGone
                    ? $"Bookmark {slot.DisplayNumber}: its DataTable or row was not found: the game has not opened it yet, or it changed — try later, or re-create it"
                    : $"Bookmark {slot.DisplayNumber} stale (game may have restarted) — re-create it";
            }
            var topName = slot.SavedTopRow?.Name ?? "-";
            _log.Info($"Bookmark loaded slot={slot.SlotIndex} addr={slot.SavedAddress} sel={slot.SavedSelectedFields.Count} top={topName} full={restoredFully}");
        }
        catch (Exception ex)
        {
            SetError(ex);
            StatusText = $"Bookmark {slot.DisplayNumber} invalid — address may no longer be valid";
            _log.Error($"Bookmark load failed slot={slot.SlotIndex}", ex);
        }
        finally
        {
            IsLoading = false;
        }
    }

    /// <summary>
    /// Re-resolve a persisted bookmark's navigation spine against the LIVE process so the
    /// bookmark survives a game restart. A saved breadcrumb's <c>Address</c> is only valid
    /// while the game process that produced it is alive — after a restart ASLR
    /// re-randomizes every pointer, so the saved leaf address and every intermediate hop
    /// are dead. The spine's FIELD identity (name + offset + deref/container kind) is
    /// stable, though, so we re-walk it from a live anchor (GWorld / GameEngine) down and
    /// rebuild each crumb with a fresh address.
    ///
    /// Returns a fresh breadcrumb list (new immutable <see cref="BreadcrumbItem"/>s with
    /// live addresses + re-attached container fields) on full success, or <c>null</c> when
    /// the spine can't be re-anchored: a root that is neither GWorld / GameEngine nor a
    /// DataTable found by its name, a hop whose field no longer matches by name+offset, or a
    /// null pointer. An in-session bookmark on a DataTable also gives null: it still holds its
    /// rows. On null the caller keeps the saved addresses — still valid within the
    /// same game process, honestly reported as stale otherwise.
    ///
    /// The world comes with it when the root is GWorld, for the GWorld-root display branch to reuse.
    /// It changes nothing of the view: the caller may yet find that the user has gone elsewhere.
    /// </summary>
    private async Task<(List<BreadcrumbItem> Spine, WorldWalkResult? World)?> TryReresolveBookmarkSpineAsync(
        IReadOnlyList<BreadcrumbItem> saved)
    {
        if (saved.Count == 0) return null;
        if (saved.Any(c => c.IsDataTableView && c.DataTableData != null)) return null;
        var root = saved[0];
        // The engine's own table classes all end so; a game's own subclass is known by the row view opened from it.
        bool isTable = saved.Count > 1 && saved[1].IsDataTableView
                       || root.TargetClassName.EndsWith("DataTable", StringComparison.OrdinalIgnoreCase);

        // Resolve the root anchor fresh. GWorld / GameEngine roots have a stable live anchor, and a DataTable opened by
        // its address is a named asset; any other address-rooted ("Custom") bookmark has nothing to re-walk from.
        string curAddr;
        WorldWalkResult? freshWorld = null;
        try
        {
            if (root.FieldName == "GWorld")
            {
                freshWorld = await _dump.WalkWorldAsync(Constants.WorldWalkMaxDepth);
                if (freshWorld == null || string.IsNullOrEmpty(freshWorld.WorldAddr)) return null;
                curAddr = freshWorld.WorldAddr;
            }
            else if (root.FieldName == "GameEngine")
            {
                var engine = await _dump.ResolveGameEngineAsync();
                if (engine is not { Found: true } || string.IsNullOrEmpty(engine.Address)) return null;
                curAddr = engine.Address;
            }
            else if (isTable)
            {
                var table = await FindBookmarkedDataTableAsync(root);
                if (table == null) return null;
                curAddr = table;
            }
            else
            {
                return null;
            }
        }
        catch (Exception ex)
        {
            _log.Warn($"Bookmark re-resolve: root anchor '{root.FieldName}' failed: {ex.Message}");
            return null;
        }

        var rebuilt = new List<BreadcrumbItem>(saved.Count)
        {
            // A class address is as dead after a restart as the object's; a table names its own class.
            CloneCrumbWithAddress(root, curAddr, isTable ? "" : root.ClassAddr, null),
        };

        // A null classAddr lets the DLL resolve the object's UClass from its vtable; only
        // struct hops carry an explicit UScriptStruct* address.
        string? curClassAddr = null;
        LiveFieldValue? pendingContainer = null;
        BreadcrumbItem? pendingContainerCrumb = null;
        DataTableWalkResult? pendingTable = null;

        for (int i = 1; i < saved.Count; i++)
        {
            var c = saved[i];

            try
            {
                if (c.IsDataTableView)
                {
                    // [BOOKMARK-DT-RESTART-2027-01-01] The row view shares the table's address. Its rows are read again,
                    // and the table must still be one of the row struct the saved label names.
                    var dt = await ReadDataTableRowsAsync(curAddr);
                    if (!c.Label.Contains($" x {dt.RowStructName}]", StringComparison.OrdinalIgnoreCase)) return null;
                    rebuilt.Add(WithDataTableRows(
                        CloneCrumbWithAddress(c, curAddr, c.ClassAddr, null, (c.FieldName, DataTableViewLabel(dt), dt.RowMapOffset)), dt));
                    pendingTable = dt;
                }
                else if (pendingTable != null)
                {
                    // A row is known by its name: its slot moves when the table changes.
                    var row = await FindDataTableRowAsync(curAddr, pendingTable, DataTableRowName(c.FieldName));
                    if (row == null || string.IsNullOrEmpty(row.DataAddr)) return null;
                    curAddr = row.DataAddr;
                    curClassAddr = pendingTable.RowStructAddr;
                    string name = $"[{row.SparseIndex}] {row.RowName}";
                    string label = c.Label.StartsWith(c.FieldName, StringComparison.Ordinal) ? name + c.Label[c.FieldName.Length..] : name;
                    rebuilt.Add(CloneCrumbWithAddress(c, curAddr, curClassAddr, null,
                        (name, label, row.SparseIndex * pendingTable.Stride + pendingTable.FNameSize)));
                    pendingTable = null;
                }
                else if (c.IsContainerView)
                {
                    // Container-view crumb shares the parent object's address; re-find the
                    // container field by name+offset and re-attach it (fresh elements).
                    var parent = await WalkForReresolveAsync(curAddr, curClassAddr);
                    var field = MatchSpineField(parent, c);
                    if (field == null || !field.IsContainerNavigable) return null;
                    var crumb = CloneCrumbWithAddress(c, curAddr, c.ClassAddr, field);
                    crumb.OwnerClassAddr = parent.ClassAddr;   // [LW-BACK-CONTAINER-HEADER-ADDR] the file never holds it
                    crumb.OwnerClassName = parent.ClassName;
                    crumb.OwnerName = OwnerViewName(rebuilt[^1], parent.Name);
                    rebuilt.Add(crumb);
                    pendingContainer = field;
                    pendingContainerCrumb = c;
                    // curAddr / curClassAddr unchanged — the element crumb does the deref.
                }
                else if (IsElementCrumb(c.FieldName))
                {
                    // Element crumb "[N]" (optionally ".Key"/".Value"): deref element N of
                    // the pending container to its target object / inline-struct address.
                    if (pendingContainer == null) return null;
                    int? idx = ParseSparseIndex(c.FieldName);
                    if (idx == null) return null;
                    var hop = ResolveContainerElementHop(pendingContainer, idx.Value, c.FieldName, c.TargetClassName);
                    // The class search refuses a map the user's Array Limit listed only in part. One walk at the map's
                    // own size lists it whole, unless no walk can: the DLL lists at most MaxWalkArrayLimit. A list
                    // shorter than the limit was not cut by it (the pairs are withheld), so a bigger one lists no more.
                    if (hop == null && pendingContainerCrumb != null
                        && ClassSearchNeedsTheWholeMap(pendingContainer, idx.Value, c.FieldName, c.TargetClassName)
                        && pendingContainer.MapCount > ArrayLimit
                        && (pendingContainer.MapElements?.Count ?? 0) >= ArrayLimit
                        && pendingContainer.MapCount <= Constants.MaxWalkArrayLimit)
                    {
                        var whole = await _dump.WalkInstanceAsync(curAddr, curClassAddr,
                            arrayLimit: pendingContainer.MapCount, previewLimit: PreviewLimit, fillGaps: FillGaps);
                        var wholeMap = MatchSpineField(whole, pendingContainerCrumb);
                        if (wholeMap != null)
                        {
                            hop = ResolveContainerElementHop(wholeMap, idx.Value, c.FieldName, c.TargetClassName);
                            if (hop != null)
                            {
                                pendingContainer = wholeMap;
                                // Back onto the container lists what its crumb holds: the map the element was found in.
                                if (rebuilt[^1].IsContainerView) rebuilt[^1].ContainerField = wholeMap;
                            }
                        }
                    }
                    if (hop == null) return null;
                    curAddr = hop.Value.Addr;
                    curClassAddr = string.IsNullOrEmpty(hop.Value.ClassAddr) ? null : hop.Value.ClassAddr;
                    var elementCrumb = CloneCrumbWithAddress(c, curAddr, curClassAddr ?? "", null);
                    // The element moved to another slot: the crumb names the slot it is in now, and its offset points
                    // there, or a CE chain from the restored view would read the old slot.
                    if (hop.Value.Index != idx.Value)
                        elementCrumb = MovedElementCrumb(elementCrumb, idx.Value, hop.Value.Index,
                                                         ContainerGeometry.MapStrideOf(pendingContainer));
                    rebuilt.Add(elementCrumb);
                    pendingContainer = null;
                    pendingContainerCrumb = null;
                }
                else if (c.IsHandleHop)
                {
                    // [BOOKMARK-RERESOLVE-HANDLE-ELEMENT] A weak pointer or delegate binding, possibly one element of
                    // a container the crumb is named after: the target comes from the walk, not from a slot offset.
                    var parent = await WalkForReresolveAsync(curAddr, curClassAddr);
                    var field = MatchSpineField(parent, c);
                    var hop = field == null ? null : ResolveHandleCrumbTarget(field, c);
                    if (hop == null) return null;
                    curAddr = hop.Value.Addr;
                    curClassAddr = null;   // object pointer — DLL resolves the class
                    int? savedIndex = HandleCrumbIndex(c.Label);
                    // The binding moved to another slot: the label names the slot it is in now.
                    var relabel = hop.Value.Index >= 0 && savedIndex != null && savedIndex != hop.Value.Index
                        ? ((string, string, int)?)(c.FieldName, c.Label[..c.Label.LastIndexOf('[')] + $"[{hop.Value.Index}]",
                                                   c.FieldOffset)
                        : null;
                    rebuilt.Add(CloneCrumbWithAddress(c, curAddr, "", null, relabel));
                }
                else
                {
                    // Plain pointer / inline-struct field hop.
                    var parent = await WalkForReresolveAsync(curAddr, curClassAddr);
                    var field = MatchSpineField(parent, c);
                    if (field == null) return null;
                    if (!string.IsNullOrEmpty(field.PtrAddress) && field.PtrAddress != "0x0")
                    {
                        curAddr = field.PtrAddress;
                        curClassAddr = null;   // object pointer — DLL resolves the class
                    }
                    else if (!string.IsNullOrEmpty(field.StructDataAddr) && field.StructDataAddr != "0x0")
                    {
                        curAddr = field.StructDataAddr;
                        curClassAddr = string.IsNullOrEmpty(field.StructClassAddr) ? null : field.StructClassAddr;
                    }
                    else
                    {
                        return null;   // field no longer navigable
                    }
                    rebuilt.Add(CloneCrumbWithAddress(c, curAddr, curClassAddr ?? "", null));
                }
            }
            catch (Exception ex)
            {
                _log.Warn($"Bookmark re-resolve: hop '{c.FieldName}' failed: {ex.Message}");
                return null;
            }
        }

        _log.Info($"Bookmark re-resolved spine from live {root.FieldName}: {rebuilt.Count} crumb(s)");
        return (rebuilt, freshWorld);
    }

    /// <summary>The row name in a row's field name, "[3] Sword"; "" when it is not one.</summary>
    private static string DataTableRowName(string fieldName)
    {
        int at = IsElementCrumb(fieldName) ? fieldName.IndexOf("] ", StringComparison.Ordinal) : -1;
        return at < 0 ? "" : fieldName[(at + 2)..];
    }

    /// <summary>[REVIEW-3853-2027-01-01] The row called <paramref name="rowName"/> of the table at
    /// <paramref name="tableAddr"/>, whose first page is <paramref name="first"/>; the rest is read while it is not found.
    /// Names are compared as the engine does, without case: a shipped game shows the spelling it met first in that run.
    /// </summary>
    private async Task<DataTableRowInfo?> FindDataTableRowAsync(string tableAddr, DataTableWalkResult first, string rowName)
    {
        const int pageSize = 256;
        if (rowName.Length == 0) return null;
        var page = first;
        for (int read = 0; ;)
        {
            var row = page.Rows.FirstOrDefault(r => string.Equals(r.RowName, rowName, StringComparison.OrdinalIgnoreCase));
            read += page.Rows.Count;
            if (row != null || page.Rows.Count == 0 || read >= first.RowCount) return row;
            page = await ReadDataTableRowsAsync(tableAddr, read, pageSize);
        }
    }

    /// <summary>[REVIEW-3853-2027-01-01] A saved reference to a row of the table on screen, moved to the slot the row of
    /// that name has now; unchanged when there is none.</summary>
    private BookmarkFieldRef DataTableRowNow(BookmarkFieldRef saved)
    {
        var name = DataTableRowName(saved.Name);
        var now = name.Length == 0 ? null
            : Fields.FirstOrDefault(f => string.Equals(DataTableRowName(f.Name), name, StringComparison.OrdinalIgnoreCase));
        return now == null ? saved : new BookmarkFieldRef(now.Name, now.Offset);
    }

    /// <summary>[BOOKMARK-DT-RESTART-2027-01-01] The live address of the DataTable a bookmark was rooted at, by its class
    /// and name; null when it is not loaded. Two tables can share a name: the one at the saved address is the bookmark's,
    /// and without one there nothing tells them apart, so none is taken.</summary>
    private async Task<string?> FindBookmarkedDataTableAsync(BreadcrumbItem table)
    {
        if (string.IsNullOrEmpty(table.Label)) return null;
        string className = string.IsNullOrEmpty(table.TargetClassName) ? "DataTable" : table.TargetClassName;
        var found = await _dump.FindInstancesAsync(className, exactMatch: true, nameFilter: table.Label);
        if (found.Aborted || found.Truncated) return null;   // another of the name may lie past what was read
        var named = found.Instances.Where(t => string.Equals(t.Name, table.Label, StringComparison.OrdinalIgnoreCase)).ToList();
        ulong saved = ParseHexAddr(table.Address);
        var pick = named.FirstOrDefault(t => ParseHexAddr(t.Address) == saved) ?? (named.Count == 1 ? named[0] : null);
        return pick?.Address;
    }

    /// <summary>Walk a UObject / struct for spine re-resolution. Uses the user's current
    /// FillGaps toggle but does NOT auto-toggle it — the named navigable fields the spine
    /// matches on come from reflection regardless of gap-fill, and the terminal display
    /// re-walks the leaf afterwards with the full auto-fill-gaps logic.</summary>
    private Task<InstanceWalkResult> WalkForReresolveAsync(string addr, string? classAddr)
        => _dump.WalkInstanceAsync(addr, classAddr, arrayLimit: ArrayLimit,
                                   previewLimit: PreviewLimit, fillGaps: FillGaps);

    /// <summary>Match a saved spine crumb to a field in a fresh parent walk. Primary key is
    /// name+offset (the stable spine identity); falls back to a UNIQUE name-only match so a
    /// small offset shift across a game patch still resolves, while refusing an ambiguous
    /// duplicate-name match.</summary>
    internal static LiveFieldValue? MatchSpineField(InstanceWalkResult walk, BreadcrumbItem crumb)
    {
        // A crumb saved when a fixed array's row was its first value names the array: that value is what it went through.
        static LiveFieldValue Value(LiveFieldValue f) => f.FixedElements?.FirstOrDefault() ?? f;
        foreach (var f in FixedArrays.WithElements(walk.Fields))
            if (f.Name == crumb.FieldName && f.Offset == crumb.FieldOffset)
                return Value(f);
        LiveFieldValue? byName = null;
        foreach (var f in FixedArrays.WithElements(walk.Fields))
        {
            if (f.Name != crumb.FieldName) continue;
            if (byName != null) return null;   // ambiguous — refuse
            byName = Value(f);
        }
        return byName;
    }

    /// <summary>
    /// [BOOKMARK-RERESOLVE-HANDLE-ELEMENT] The live object a handle crumb reaches through <paramref name="field"/>,
    /// and the element it is in (-1 for a single weak pointer or delegate). Locate puts a hop through one element of
    /// a weak array, a delegate's invocation list or a struct element's weak member in ONE crumb named after the
    /// container, the element's index in its label, so the target is taken from the walk's element list. Bindings
    /// are added in whatever order the game runs its code, so the element must still hold the class the crumb
    /// reached; when it does not, the one listed element that does is taken. None, two, or a list cut short with the
    /// saved slot wrong answer null, and the caller keeps the saved addresses rather than land on another object.
    /// A map or set is not answered: the walk lists no members of their struct elements. Nor is a struct element
    /// holding a handle member the walk cannot resolve (any but a top-level weak pointer), as the crumb does not say
    /// which member the hop went through.
    /// </summary>
    internal static (string Addr, int Index)? ResolveHandleCrumbTarget(LiveFieldValue field, BreadcrumbItem crumb)
    {
        if (IsLivePtr(field.PtrAddress)) return (field.PtrAddress, -1);
        int? index = HandleCrumbIndex(crumb.Label);
        if (index == null || field.ArrayElements == null || string.IsNullOrEmpty(field.ArrayInnerType)) return null;

        var expected = crumb.TargetClassName ?? "";
        bool structs = field.ArrayInnerType == "StructProperty";
        (string Addr, string Cls)? TargetOf(ArrayElementValue e)
        {
            if (!structs) return IsLivePtr(e.PtrAddress) ? (e.PtrAddress, e.PtrClassName) : null;
            var members = e.StructFields ?? new List<StructSubFieldValue>();
            // Locate also follows delegate, soft, lazy, optional and nested-struct members, and the crumb does not say
            // which member it took; the walk shows a pointer for a top-level weak member only. Beside such a member
            // the visible weak one may not be the one the hop went through.
            if (members.Any(sf => sf.TypeName is "StructProperty" or "OptionalProperty"
                                  || (CeXmlExportService.IsHandleSlotType(sf.TypeName) && sf.TypeName != "WeakObjectProperty")))
                return null;
            (string, string)? only = null;
            foreach (var sf in members)
            {
                if (!CeXmlExportService.IsHandleSlotType(sf.TypeName) || !IsLivePtr(sf.PtrAddress)) continue;
                if (expected.Length > 0 && !string.Equals(sf.PtrClassName, expected, StringComparison.Ordinal)) continue;
                if (only != null) return null;   // two members fit -- refuse
                only = (sf.PtrAddress, sf.PtrClassName);
            }
            return only;
        }
        bool Fits((string Addr, string Cls)? t)
            => t != null && (expected.Length == 0 || string.Equals(t.Value.Cls, expected, StringComparison.Ordinal));

        var saved = field.ArrayElements.FirstOrDefault(e => e.Index == index.Value);
        var atSaved = saved == null ? null : TargetOf(saved);
        if (Fits(atSaved)) return (atSaved!.Value.Addr, index.Value);
        if (expected.Length == 0 || field.ArrayElements.Count < field.ArrayCount) return null;

        (string Addr, int Index)? found = null;
        foreach (var e in field.ArrayElements)
        {
            var t = TargetOf(e);
            if (!Fits(t)) continue;
            if (found != null) return null;   // ambiguous -- refuse
            found = (t!.Value.Addr, e.Index);
        }
        return found;
    }

    private static bool IsLivePtr(string? addr) => !string.IsNullOrEmpty(addr) && addr != "0x0";

    /// <summary>The element index a Locate handle crumb carries at the end of its label ("Name[3]"), or null.</summary>
    internal static int? HandleCrumbIndex(string? label)
    {
        if (string.IsNullOrEmpty(label) || label[^1] != ']') return null;
        int open = label.LastIndexOf('[');
        return open >= 0 && int.TryParse(label.AsSpan(open + 1, label.Length - open - 2),
                                         System.Globalization.NumberStyles.None,
                                         System.Globalization.CultureInfo.InvariantCulture, out int n)
            ? n : null;
    }

    /// <summary>True for a container ELEMENT crumb ("[N]", "[N].Key", "[N].Value").</summary>
    internal static bool IsElementCrumb(string fieldName)
        => !string.IsNullOrEmpty(fieldName) && fieldName.Length >= 2 && fieldName[0] == '[';

    /// <summary>
    /// Resolve a container element crumb to its drill target (object pointer address, or an
    /// inline-struct data address + UScriptStruct*). Mirrors the element-address maths in
    /// <see cref="PopulateArrayContainerFields"/> / <see cref="PopulateMapContainerFields"/>
    /// / <see cref="PopulateSetContainerFields"/>. Returns null when the element (or its
    /// pointer) is missing, so re-resolution bails to the saved-address fallback.
    /// </summary>
    /// <remarks>[LW-SUBSYSTEM-COLLECTION] A map's object VALUE is also checked against
    /// <paramref name="expectedClassName"/>, the class the crumb reached when it was saved: a sparse index is not
    /// stable across a restart (a subsystem map fills in registration order), so when the saved slot no longer holds
    /// that class the one element that does is taken instead, and <c>Index</c> says which. No such element, or more
    /// than one, answers null: the caller falls back to the saved addresses rather than land on another object. A
    /// map listing fewer elements than it holds answers null too, as the unlisted ones may hold the class. An
    /// empty <paramref name="expectedClassName"/> (a crumb saved before the class was known) keeps the index alone.</remarks>
    internal static (string Addr, string ClassAddr, int Index)? ResolveContainerElementHop(
        LiveFieldValue container, int index, string crumbName, string? expectedClassName = null)
    {
        if (ClassGuardSearches(container, index, crumbName, expectedClassName))
        {
            // A list cut at the walk's element limit hides the slots past it, the saved one among them: an element
            // of the class it does list is unique only among the listed ones.
            if (ClassSearchNeedsTheWholeMap(container, index, crumbName, expectedClassName)) return null;
            ContainerElementValue? only = null;
            foreach (var e in container.MapElements ?? new List<ContainerElementValue>())
            {
                if (!string.Equals(e.ValuePtrClassName, expectedClassName, StringComparison.Ordinal)) continue;
                if (only != null) return null;   // ambiguous -- refuse
                only = e;
            }
            if (only == null) return null;
            index = only.Index;
        }
        var hop = ResolveContainerElementHopAt(container, index, crumbName);
        return hop == null ? null : (hop.Value.Addr, hop.Value.ClassAddr, index);
    }

    /// <summary>True when <see cref="ResolveContainerElementHop"/> searches the map for the crumb's class: the crumb
    /// names one, reached a map's object value, and its saved slot no longer holds that class.</summary>
    private static bool ClassGuardSearches(
        LiveFieldValue container, int index, string crumbName, string? expectedClassName)
    {
        if (string.IsNullOrEmpty(expectedClassName) || !IsMapObjectValueHop(container, crumbName)) return false;
        var atIndex = container.MapElements?.FirstOrDefault(e => e.Index == index);
        return atIndex == null || !string.Equals(atIndex.ValuePtrClassName, expectedClassName, StringComparison.Ordinal);
    }

    /// <summary>True when <see cref="ResolveContainerElementHop"/> refuses this crumb only because the map is listed
    /// in part: the same map listed whole may answer it.</summary>
    internal static bool ClassSearchNeedsTheWholeMap(
        LiveFieldValue container, int index, string crumbName, string? expectedClassName)
        => ClassGuardSearches(container, index, crumbName, expectedClassName)
           && (container.MapElements?.Count ?? 0) < container.MapCount;

    /// <summary>True when <see cref="ResolveContainerElementHopAt"/> answers this crumb with a map element's object
    /// value: the container is a map (not an array, which it tests first), the crumb is not a ".Key" crumb, and the
    /// value is not an inline struct.</summary>
    private static bool IsMapObjectValueHop(LiveFieldValue container, string crumbName)
        => !(container.ArrayCount > 0 && !string.IsNullOrEmpty(container.ArrayInnerType))
           && container.MapCount > 0 && !string.IsNullOrEmpty(container.MapKeyType)
           && !crumbName.EndsWith(".Key", StringComparison.Ordinal)
           && !(container.MapValueType == "StructProperty" && !string.IsNullOrEmpty(container.MapValueStructAddr));

    private static (string Addr, string ClassAddr)? ResolveContainerElementHopAt(
        LiveFieldValue container, int index, string crumbName)
    {
        // --- Array ---
        if (container.ArrayCount > 0 && !string.IsNullOrEmpty(container.ArrayInnerType))
        {
            if (container.ArrayInnerType == "StructProperty"
                && !string.IsNullOrEmpty(container.ArrayStructClassAddr))
            {
                ulong dataBase = ParseHexAddr(container.ArrayDataAddr);
                if (dataBase != 0 && container.ArrayElemSize > 0)
                    return ($"0x{dataBase + (ulong)(index * container.ArrayElemSize):X}",
                            container.ArrayStructClassAddr);
                return null;
            }
            var elem = container.ArrayElements?.FirstOrDefault(e => e.Index == index);
            return (elem != null && !string.IsNullOrEmpty(elem.PtrAddress) && elem.PtrAddress != "0x0")
                ? (elem.PtrAddress, "") : null;
        }

        // --- Map (value by default; key when the crumb names ".Key") ---
        if (container.MapCount > 0 && !string.IsNullOrEmpty(container.MapKeyType))
        {
            bool wantKey = crumbName.EndsWith(".Key", StringComparison.Ordinal);
            if (!wantKey && container.MapValueType == "StructProperty"
                && !string.IsNullOrEmpty(container.MapValueStructAddr))
            {
                ulong dataBase = ParseHexAddr(container.MapDataAddr);
                int valOffset = ContainerGeometry.MapValueOffsetOf(container);
                int stride = ContainerGeometry.MapStrideOf(container);
                if (dataBase != 0 && stride > 0)
                    return ($"0x{dataBase + (ulong)(index * stride) + (ulong)valOffset:X}",
                            container.MapValueStructAddr);
                return null;
            }
            var elem = container.MapElements?.FirstOrDefault(e => e.Index == index);
            if (elem == null) return null;
            var ptr = wantKey ? elem.KeyPtrAddress : elem.ValuePtrAddress;
            return (!string.IsNullOrEmpty(ptr) && ptr != "0x0") ? (ptr, "") : null;
        }

        // --- Set ---
        if (container.SetCount > 0 && !string.IsNullOrEmpty(container.SetElemType))
        {
            if (container.SetElemType == "StructProperty"
                && !string.IsNullOrEmpty(container.SetElemStructAddr))
            {
                ulong dataBase = ParseHexAddr(container.SetDataAddr);
                int stride = ContainerGeometry.SetStrideOf(container);
                if (dataBase != 0 && stride > 0)
                    return ($"0x{dataBase + (ulong)(index * stride):X}", container.SetElemStructAddr);
                return null;
            }
            var elem = container.SetElements?.FirstOrDefault(e => e.Index == index);
            return (elem != null && !string.IsNullOrEmpty(elem.KeyPtrAddress) && elem.KeyPtrAddress != "0x0")
                ? (elem.KeyPtrAddress, "") : null;
        }

        return null;
    }

    /// <summary>Parse a "0x..." address string to ulong (0 on empty / malformed).</summary>
    internal static ulong ParseHexAddr(string addr)
    {
        if (string.IsNullOrEmpty(addr)) return 0;
        var s = addr.Replace("0x", "").Replace("0X", "");
        return ulong.TryParse(s, System.Globalization.NumberStyles.HexNumber, null, out var v) ? v : 0;
    }

    /// <summary>Build a fresh breadcrumb from a saved spine crumb with a re-resolved
    /// address / class / container field, copying the (stable) spine identity verbatim unless
    /// <paramref name="slot"/> names the container slot the element is in now.
    /// <see cref="BreadcrumbItem"/>'s address and class are init-only, so re-resolution rebuilds
    /// rather than mutates.</summary>
    private static BreadcrumbItem CloneCrumbWithAddress(
        BreadcrumbItem src, string addr, string classAddr, LiveFieldValue? containerField,
        (string FieldName, string Label, int FieldOffset)? slot = null)
        => new()
        {
            Address = addr,
            Label = slot?.Label ?? src.Label,
            ClassAddr = classAddr,
            FieldOffset = slot?.FieldOffset ?? src.FieldOffset,
            FieldName = slot?.FieldName ?? src.FieldName,
            TargetClassName = src.TargetClassName,
            IsPointerDeref = src.IsPointerDeref,
            IsHandleHop = src.IsHandleHop,
            ScrollHintFieldName = src.ScrollHintFieldName,
            IsContainerView = src.IsContainerView,
            ContainerField = containerField ?? src.ContainerField,
            IsDataTableView = src.IsDataTableView,
            DataTableData = src.DataTableData,
            OwnerClassAddr = src.OwnerClassAddr,
            OwnerClassName = src.OwnerClassName,
            OwnerName = src.OwnerName,
        };

    /// <summary>[LW-SUBSYSTEM-COLLECTION] An element crumb moved from slot <paramref name="from"/> to slot
    /// <paramref name="to"/> of a container whose slots are <paramref name="stride"/> bytes apart. The "[N]" that opens
    /// its field name (and its label, when the label is the slot) names the new slot, and its offset moves by whole
    /// slots, which keeps whatever within-slot offset it carried (a map value's).</summary>
    internal static BreadcrumbItem MovedElementCrumb(BreadcrumbItem src, int from, int to, int stride)
    {
        string oldSlot = $"[{from}]", newSlot = $"[{to}]";
        string Renamed(string s) => s.StartsWith(oldSlot, StringComparison.Ordinal) ? newSlot + s[oldSlot.Length..] : s;
        return CloneCrumbWithAddress(src, src.Address, src.ClassAddr, null,
            (Renamed(src.FieldName), Renamed(src.Label), src.FieldOffset + (to - from) * stride));
    }

    /// <summary>[W4-BOOKMARK-DT] The row view's crumb with re-walked rows, in the in-session shape
    /// (<see cref="BreadcrumbItem.DataTableData"/> plus the synthetic RowMap container field), so Refresh
    /// and Back treat a restored view exactly like one navigated to live.</summary>
    private static BreadcrumbItem WithDataTableRows(BreadcrumbItem src, DataTableWalkResult dt) => new()
    {
        Address = src.Address,
        Label = src.Label,
        ClassAddr = src.ClassAddr,
        FieldOffset = src.FieldOffset,
        FieldName = src.FieldName,
        TargetClassName = src.TargetClassName,
        IsPointerDeref = src.IsPointerDeref,
        IsHandleHop = src.IsHandleHop,
        ScrollHintFieldName = src.ScrollHintFieldName,
        IsContainerView = true,
        ContainerField = SyntheticRowMapField(dt, src.Address),
        IsDataTableView = true,
        DataTableData = dt,
        OwnerClassAddr = src.OwnerClassAddr,
        OwnerClassName = src.OwnerClassName,
        OwnerName = src.OwnerName,
    };

    /// <summary>[W4-BOOKMARK-DT] Re-walk a bookmarked DataTable's rows at the saved address, accepted only
    /// when the row struct is the one saved (<c>DataTable&lt;RowStruct&gt;</c> is the view's class name). The
    /// DLL refuses an address that is not a DataTable, which arrives here as an exception.</summary>
    private async Task<DataTableWalkResult?> TryRewalkBookmarkedDataTableAsync(BreadcrumbItem crumb, string savedClassName)
    {
        try
        {
            var dt = await ReadDataTableRowsAsync(crumb.Address);
            return string.Equals($"DataTable<{dt.RowStructName}>", savedClassName, StringComparison.Ordinal) ? dt : null;
        }
        catch (Exception ex)
        {
            _log.Warn($"Bookmark: DataTable re-walk at {crumb.Address} failed: {ex.Message}");
            return null;
        }
    }

    /// <summary>[LEAD-BOOKMARK-DT-ROWVIEW-NOT-LAST] Re-walk the rows of a DataTable row view the bookmark sits below,
    /// accepted only when the table names the row struct <paramref name="rowCrumb"/> was drilled into. The bookmark's
    /// saved class name is that row's, not the table's, so it cannot guard this walk.</summary>
    private async Task<DataTableWalkResult?> TryRewalkDataTableAboveRowAsync(BreadcrumbItem crumb, BreadcrumbItem rowCrumb)
    {
        var rowStruct = ParseHexAddr(rowCrumb.ClassAddr);
        if (rowStruct == 0) return null;
        try
        {
            var dt = await ReadDataTableRowsAsync(crumb.Address);
            return ParseHexAddr(dt.RowStructAddr) == rowStruct ? dt : null;
        }
        catch (Exception ex)
        {
            _log.Warn($"Bookmark: DataTable re-walk at {crumb.Address} failed: {ex.Message}");
            return null;
        }
    }

    [RelayCommand]
    private void ClearBookmark(BookmarkSlot? slot)
    {
        if (slot == null) return;
        slot.IsOccupied = false;  // also refreshes the computed TooltipText (empty hint)
        slot.Label = "";
        slot.SavedBreadcrumbs.Clear();
        slot.SavedAddress = "";
        slot.SavedObjectName = "";
        slot.SavedClassName = "";
        slot.SavedClassAddr = "";
        slot.SavedCachedWorld = null;
        slot.SavedSelectedFields.Clear();
        slot.SavedTopRow = null;
    }

    /// <summary>Clear all bookmark slots IN MEMORY (called on connect/disconnect).
    /// Does NOT touch the persisted file — that only happens on the user's explicit
    /// "clear all" (<see cref="ClearAllBookmarksAndPersist"/>).</summary>
    public void ClearAllBookmarks()
    {
        foreach (var slot in BookmarkSlots)
            ClearBookmark(slot);
        _replacedSpine = null;
        IsBookmarkSaveMode = false;
    }

    /// <summary>User action — clear ONE slot and persist the change to disk.</summary>
    [RelayCommand]
    private void ClearBookmarkSlot(BookmarkSlot? slot)
    {
        if (slot == null) return;
        ClearBookmark(slot);     // in-memory reset
        PersistBookmarks();
    }

    /// <summary>User action — clear ALL slots and delete the game's bookmark file.</summary>
    [RelayCommand]
    private void ClearAllBookmarksAndPersist()
    {
        ClearAllBookmarks();
        if (_bookmarks != null && !string.IsNullOrEmpty(_activePeHash))
            _bookmarks.Delete(_activePeHash);
        OnPropertyChanged(nameof(AnyBookmarkOccupied));
        OnPropertyChanged(nameof(ShowBookmarkBar));
        StatusText = "All bookmarks cleared";
    }

    /// <summary>True when any slot is occupied — gates the "clear all" button visibility.</summary>
    public bool AnyBookmarkOccupied => BookmarkSlots.Any(s => s.IsOccupied);

    // ── Per-game bookmark persistence ──────────────────────────────────────

    /// <summary>Write the current occupied slots to the active game's file. No-op
    /// without a store / active game, or while hydrating (suppressed).</summary>
    private void PersistBookmarks()
    {
        OnPropertyChanged(nameof(AnyBookmarkOccupied));
        OnPropertyChanged(nameof(ShowBookmarkBar));
        if (_bookmarks == null || _suppressBookmarkPersist || string.IsNullOrEmpty(_activePeHash)) return;
        try
        {
            var file = new BookmarkFile { PeHash = _activePeHash };
            foreach (var slot in BookmarkSlots)
                if (slot.IsOccupied)
                    file.Slots.Add(ToPersisted(slot));
            _bookmarks.Save(_activePeHash, file);
        }
        catch (Exception ex)
        {
            _log.Error($"PersistBookmarks failed (pe={_activePeHash})", ex);
        }
    }

    /// <summary>Load the given game's bookmarks into the slots, replacing whatever's
    /// in memory. Called from MainWindowViewModel on connect / game-change. Hydration
    /// is suppressed so it doesn't re-save, and addresses are kept as same-process
    /// fast-path hints (the load path validates + degrades on a game restart).</summary>
    public void LoadBookmarksForGame(string peHash)
    {
        _activePeHash = peHash ?? "";
        if (_bookmarks == null || string.IsNullOrEmpty(_activePeHash)) return;

        _suppressBookmarkPersist = true;
        try
        {
            foreach (var slot in BookmarkSlots) ClearBookmark(slot);   // start clean (idempotent)

            var file = _bookmarks.Load(_activePeHash);
            foreach (var pb in file.Slots)
            {
                if (pb.SlotIndex >= 0 && pb.SlotIndex < BookmarkSlots.Count)
                    HydrateSlot(BookmarkSlots[pb.SlotIndex], pb);
            }
            _log.Info($"Bookmarks loaded for pe={_activePeHash}: {file.Slots.Count} slot(s)");
        }
        catch (Exception ex)
        {
            _log.Error($"LoadBookmarksForGame failed (pe={_activePeHash})", ex);
        }
        finally
        {
            _suppressBookmarkPersist = false;
            OnPropertyChanged(nameof(AnyBookmarkOccupied));
        OnPropertyChanged(nameof(ShowBookmarkBar));
        }
    }

    private static PersistedBookmark ToPersisted(BookmarkSlot slot) => new()
    {
        SlotIndex = slot.SlotIndex,
        Label = slot.Label,
        SavedObjectName = slot.SavedObjectName,
        SavedClassName = slot.SavedClassName,
        SavedAddress = slot.SavedAddress,
        SavedClassAddr = slot.SavedClassAddr,
        Breadcrumbs = slot.SavedBreadcrumbs.Select(bc => new PersistedCrumb
        {
            Address = bc.Address,
            Label = bc.Label,
            ClassAddr = bc.ClassAddr,
            FieldOffset = bc.FieldOffset,
            FieldName = bc.FieldName,
            TargetClassName = bc.TargetClassName,
            IsPointerDeref = bc.IsPointerDeref,
            IsContainerView = bc.IsContainerView,
            IsDataTableView = bc.IsDataTableView,   // [W4-BOOKMARK-DT]
            IsHandleHop = bc.IsHandleHop,           // [CEXML-HANDLE-HOP]
        }).ToList(),
        SelectedFields = slot.SavedSelectedFields
            .Select(f => new PersistedFieldRef { Name = f.Name, Offset = f.Offset }).ToList(),
        TopRow = slot.SavedTopRow is { } t ? new PersistedFieldRef { Name = t.Name, Offset = t.Offset } : null,
    };

    // Rebuild a live BookmarkSlot from its persisted form. The breadcrumb's live-only
    // members (ContainerField / DataTableData) are left null and SavedCachedWorld stays
    // null — the load path re-walks GWorld or re-synthesizes the container as needed.
    private static void HydrateSlot(BookmarkSlot slot, PersistedBookmark pb)
    {
        slot.Label = pb.Label;
        slot.SavedObjectName = pb.SavedObjectName;
        slot.SavedClassName = pb.SavedClassName;
        slot.SavedAddress = pb.SavedAddress;
        slot.SavedClassAddr = pb.SavedClassAddr;
        slot.SavedCachedWorld = null;
        slot.SavedBreadcrumbs = pb.Breadcrumbs.Select(c => new BreadcrumbItem
        {
            Address = c.Address,
            Label = c.Label,
            ClassAddr = c.ClassAddr,
            FieldOffset = c.FieldOffset,
            FieldName = c.FieldName,
            TargetClassName = c.TargetClassName,
            IsPointerDeref = c.IsPointerDeref,
            IsContainerView = c.IsContainerView,
            IsDataTableView = c.IsDataTableView,    // [W4-BOOKMARK-DT] the rows stay null: the load path re-walks them
            IsHandleHop = c.IsHandleHop,            // [CEXML-HANDLE-HOP]
        }).ToList();
        slot.SavedSelectedFields = pb.SelectedFields
            .Select(f => new BookmarkFieldRef(f.Name, f.Offset)).ToList();
        slot.SavedTopRow = pb.TopRow is { } t ? new BookmarkFieldRef(t.Name, t.Offset) : null;
        slot.IsOccupied = true;   // marks filled + refreshes the tooltip
    }

    [RelayCommand]
    private async Task ExportCeXmlAsync()
    {
        if (string.IsNullOrEmpty(CurrentAddress) || Breadcrumbs.Count == 0) return;
        if (IsExporting) return;   // an export is already running — its Cancel button is showing
        if (RefuseWhileGridBehindSpine("Copy CE XML")) return;   // [A4-NAV-BACKFIRST-GRAFT]
        if (RefuseOnDefinitionView(ExportCeLabel)) return;

        // Record what this heavy operation costs the DLL dispatcher. Automatic
        // rather than a measurement session: the evidence then accumulates from
        // real use instead of only the scenario somebody thought to test. Degrades
        // to a no-op when not connected; never affects the operation.
        await using var _perf = await Services.DiagnosticsProbe.BeginAsync(_dump, _log, "Copy CE XML");

        var cts = _exportCts = new CancellationTokenSource();
        try
        {
            ClearStatus();
            IsLoading = true;
            IsExporting = true;

            // Container view: strip container breadcrumb, use original ContainerField.
            // Container breadcrumbs share the parent's Address, which causes CleanBreadcrumbs
            // to falsely detect a cycle and remove them. Using parent breadcrumbs + ContainerField
            // lets EmitFields dispatch to EmitMapProperty/EmitArrayProperty/EmitSetProperty correctly.
            var lastBc = Breadcrumbs[^1];
            var isContainerView = lastBc.IsContainerView && lastBc.ContainerField != null;
            var breadcrumbsForXml = isContainerView
                ? (IReadOnlyList<BreadcrumbItem>)Breadcrumbs.Take(Breadcrumbs.Count - 1).ToList()
                : Breadcrumbs;
            var fieldsForXml = isContainerView
                ? new List<LiveFieldValue> { lastBc.ContainerField! }
                : new List<LiveFieldValue>(Fields);
            // The limit warning reads the arrays' own rows, which the export has only the values of.
            var fieldsForWarning = fieldsForXml;
            fieldsForXml = FixedArrays.Expand(fieldsForXml);

            // Drop everything above the last hop that has no offset (a GWorld actor-list
            // entry, a World-Partition recovery hop). Those are reached by a BACK-reference
            // — an actor's Outer, ULevel::OwningWorld — so no forward offset exists and a
            // chain through it would read [UWorld + 0], i.e. the world's vtable.
            // Re-rooting there costs restart-stability and buys a chain that is right.
            // [A4-PARENT-CRUMB-VTABLE] Collapse cycles FIRST, then anchor. A Parent detour to an
            // Outer off the spine (a -1 hop) that drills back onto the spine makes a cycle;
            // anchoring first would cut at the -1 before the collapse could remove it, turning a
            // restart-stable GWorld chain into a session-only address. A cycle
            // collapse is always sound (it keeps a real prefix to the first occurrence of an
            // address), and the generators' own CleanBreadcrumbs is then a no-op. The note and the
            // log compare against the CLEANED spine, or a plain cycle collapse would read as a
            // re-anchor.
            var cleanedForXml = CeXmlExportService.CleanBreadcrumbs(breadcrumbsForXml);
            var reanchoredForXml = CeXmlExportService.AnchorAtLastUnchainableHop(cleanedForXml);
            var reanchorWarn = ReanchorNote(cleanedForXml, reanchoredForXml);
            LogReanchor(cleanedForXml, reanchoredForXml);
            breadcrumbsForXml = reanchoredForXml;

            _log.Info($"CEXML export: containerView={isContainerView} bcCount={breadcrumbsForXml.Count} | BC={FormatBreadcrumbTrace()}");

            // Pre-check CleanBreadcrumbs to log any cycle removals
            var cleaned = CeXmlExportService.CleanBreadcrumbs(breadcrumbsForXml);
            if (cleaned.Count != breadcrumbsForXml.Count)
            {
                _log.Info($"CEXML CleanBC: {breadcrumbsForXml.Count}→{cleaned.Count} removed={breadcrumbsForXml.Count - cleaned.Count}");
                for (int i = 0; i < cleaned.Count; i++)
                {
                    var bc = cleaned[i];
                    var flags = bc.IsContainerView ? "C" : bc.IsHandleHop ? "H" : bc.IsPointerDeref ? "P" : "S";
                    _log.Info($"  [{i}] {bc.FieldName ?? bc.Label} ({flags}) off={FormatCrumbOffset(bc.FieldOffset)} addr={bc.Address}");
                }
            }

            // Unified drilldown resolve (docs/ce-export-drilldown-spec.md Phase A):
            // structs (flatten) + pointers + CONTAINER ELEMENT VALUES (Map/Set/struct-
            // array values that are themselves structs/objects), recursively to
            // CsxDrilldownDepth — so a Map<Name, Struct> / Set<Struct> / nested
            // Map-of-Struct expands in the export, matching what the UI can drill.
            StatusText = CsxDrilldownDepth > 0
                ? "Resolving struct + pointer + container fields..."
                : "Resolving struct fields...";
            var resolvedStructs = new Dictionary<string, List<LiveFieldValue>>(StringComparer.Ordinal);
            var resolvedInstances = new Dictionary<string, List<LiveFieldValue>>(StringComparer.Ordinal);
            int lastShown = 0;
            // [CEXPORT-ENUMNAMES-NOTE] The resolve's own walks may be the first to meet an enum, and so the latch.
            using var latchWatch = CeXmlExportService.WatchEnumNamesLatch(out var latchSeen);
            await CeXmlExportService.ResolveDrilldownAsync(
                _dump, fieldsForXml, resolvedStructs, resolvedInstances,
                depth: CsxDrilldownDepth, arrayLimit: ArrayLimit,
                onWalk: () =>
                {
                    // Live indicator: objects (structs + pointer targets) resolved so far,
                    // throttled so a deep/wide map doesn't spam the bound StatusText.
                    int n = resolvedStructs.Count + resolvedInstances.Count;
                    if (n - lastShown >= 16) { lastShown = n; StatusText = $"Resolving… {n} objects"; }
                },
                // Lean payload: this resolve feeds a CE XML export, which reads
                // structure (name/offset/type/drill-down) and never a live VALUE.
                // Fewer bytes on the pipe and less UI parsing (multipipe-eval.md 10.6), which
                // batching cannot save.
                lean: true,
                ct: cts.Token);

            var rootBc = breadcrumbsForXml[0];

            // AOB mode requires a GWorld-rooted breadcrumb chain. When the object was
            // opened via Instance Finder / Address Lookup there is no GWorld→object path,
            // so we fall back to direct-address mode to avoid generating a wrong base.
            var isGWorldRoot = rootBc.FieldName == "GWorld";
            var useAob = UseAobSymbol && isGWorldRoot && !string.IsNullOrEmpty(_engineState?.GWorldAob);
            // [AOBM-EXPORT-SYM-REST] No AOB, but the game exports GWorld: root the table at that CE symbol instead,
            // DEREFERENCED. The address root is the UWorld object (the GWorld crumb's Address); the export names the
            // slot holding it, so [GWorld] is the same object -- a root at GWorld reads every child one level short.
            var exportRoot = UseAobSymbol && isGWorldRoot && !useAob && GWorldExportSymbol.Length > 0
                ? $"[{GWorldExportSymbol}]" : "";
            if (UseAobSymbol && !isGWorldRoot)
                _log.Info("CEXML: AOB requested but root is not GWorld — falling back to direct address");

            StatusText = "Generating CE XML...";
            _enumNamesFailed |= latchSeen.Value;
            var exportNotes = ExportNotes(fieldsForXml.Concat(resolvedStructs.Values.Concat(resolvedInstances.Values).SelectMany(v => v)));
            string xml;
            if (useAob)
            {
                xml = CeXmlExportService.GenerateAobWrappedXml(
                    rootBc.Label, breadcrumbsForXml, fieldsForXml,
                    _engineState!.GWorldAob, _engineState.GWorldAobPos, _engineState.GWorldAobLen,
                    _engineState.CeModuleName,
                    resolvedStructs,
                    collapsePointerNodes: CollapsePointerNodes,
                    maxDropDownEntries: DropDownLimit,
                    ceStringLength: CeStringLength,
                    ceEditableStrings: CeEditableStrings,
                    ceFindEntries: CeFindEntries,
                    ceFindSkipFlatUpTo: CeFindSkipFlatUpTo,
                    resolvedInstances: resolvedInstances,
                    flattenChain: CollapseChain,
                    descShowOffset: DescShowOffset,
                    descShowType: DescShowType,
                    dedupShared: DedupSharedObjects,
                    excludeSystemComponents: ExcludeSystemComponents,
                    flattenGasAttributes: FlattenGasAttributes,
                    flattenLeafStructs: FlattenLeafStructs,
                    flattenLeafRecords: FlattenLeafRecords,
                    altColorEnabled: FlattenColorEnabled,
                    altRowColorEvenRgb: FlattenColorEven,
                    altRowColorOddRgb: FlattenColorOdd,
                    collapseLeafPointers: CollapseLeafPointers,
                    collapseLeafMaxFields: CollapseLeafMaxFields,
                    headerNotes: exportNotes);
            }
            else
            {
                var rootAddress = exportRoot.Length > 0 ? exportRoot : AddressHelper.FormatAddress(
                    rootBc.Address, _engineState?.CeModuleName, _engineState?.ModuleBase, AddrFormat);
                xml = CeXmlExportService.GenerateHierarchicalXml(
                    rootAddress, rootBc.Label, breadcrumbsForXml, fieldsForXml, resolvedStructs,
                    collapsePointerNodes: CollapsePointerNodes,
                    maxDropDownEntries: DropDownLimit,
                    ceStringLength: CeStringLength,
                    ceEditableStrings: CeEditableStrings,
                    ceFindEntries: CeFindEntries,
                    ceFindSkipFlatUpTo: CeFindSkipFlatUpTo,
                    resolvedInstances: resolvedInstances,
                    flattenChain: CollapseChain,
                    descShowOffset: DescShowOffset,
                    descShowType: DescShowType,
                    dedupShared: DedupSharedObjects,
                    excludeSystemComponents: ExcludeSystemComponents,
                    flattenGasAttributes: FlattenGasAttributes,
                    flattenLeafStructs: FlattenLeafStructs,
                    flattenLeafRecords: FlattenLeafRecords,
                    altColorEnabled: FlattenColorEnabled,
                    altRowColorEvenRgb: FlattenColorEven,
                    altRowColorOddRgb: FlattenColorOdd,
                    collapseLeafPointers: CollapseLeafPointers,
                    collapseLeafMaxFields: CollapseLeafMaxFields,
                    headerNotes: exportNotes);
            }

            if (!await Helpers.ClipboardDelivery.TryAsync(_platform, xml))
            {
                // The status below counts objects and XML lines from what was BUILT, not
                // from what arrived, so it reads identically over a clipboard that never
                // took the write.
                StatusText = "";
                SetError(Helpers.ClipboardDelivery.FailureText("the CE XML"));
                _log.Warn($"CE XML for {CurrentClassName} was built ({xml.Length} chars) but " +
                          "the clipboard refused the write");
                return;
            }
            var limitWarn = BuildContainerLimitWarning(fieldsForWarning, ArrayLimit,
                nested: resolvedStructs.Values.Concat(resolvedInstances.Values).SelectMany(v => v));
            var aobFallbackWarn = (UseAobSymbol && !isGWorldRoot) ? "AOB skipped (no GWorld path)" : null;
            // Final indicator: objects (structs + pointer targets) walked + XML line count.
            int objCount = resolvedStructs.Count + resolvedInstances.Count;
            int lineCount = xml.Count(c => c == '\n') + 1;
            var statusExtra = ExportStatusExtra(aobFallbackWarn, limitWarn);
            var truncWarn = CeXmlExportService.LastExportTruncated
                ? " ⚠ Truncated (object graph too large) — lower Drill Depth or use Copy CE Field"
                : "";
            var sysWarn = CeXmlExportService.LastSystemFieldsSkipped > 0
                ? $" {CeXmlExportService.LastSystemFieldsSkipped} system fields hidden"
                : "";
            StatusText = $"Copied: {objCount} objects, {lineCount} XML lines.{statusExtra}{truncWarn}{sysWarn}{reanchorWarn}"
                       + CeXmlExportService.EnumNamesStatus(exportNotes);
            _log.Info($"CE XML copied to clipboard for {CurrentClassName} (AOB={useAob}, " +
                $"descOffset={DescShowOffset}, descType={DescShowType}, " +
                $"{resolvedStructs.Count} structs / {resolvedInstances.Count} pointers resolved, depth={CsxDrilldownDepth})");
        }
        catch (OperationCanceledException) when (cts.IsCancellationRequested)
        {
            // Cancelled through our token — not an error (ExportCancelledByUser says by whom); leave
            // the clipboard untouched. The token guard matters: a bare OCE that is NOT from our
            // token (e.g. PipeClient's "Pipe disconnected during send") must fall through to the
            // generic handler so a real mid-export disconnect isn't mislabeled as a user cancellation.
            if (ExportCancelledByUser(cts, "CE XML export")) StatusText = "Export cancelled.";
        }
        catch (Exception ex)
        {
            StatusText = "";
            SetError(ex);
            _log.Error("Failed to export CE XML", ex);
        }
        finally
        {
            IsLoading = false;
            IsExporting = false;
            if (ReferenceEquals(_exportCts, cts)) _exportCts = null;
            cts.Dispose();
        }
    }

    /// <summary>Abort the in-flight Copy CE XML / Copy CE Field export (cancels the
    /// ResolveDrilldown pipe-walk). Shared by both export commands — only one runs at a
    /// time (guarded by <see cref="IsExporting"/>). No-op if nothing is exporting.</summary>
    [RelayCommand]
    private void CancelExport() => _exportCts?.Cancel();

    /// <summary>Whether the user cancelled this export, logged either way. False when a disconnect did: the
    /// disconnect already cleared the status line, and "Export cancelled." over it would claim a Cancel nobody
    /// pressed. [LW-DISCONNECT-STALE-STATUS]</summary>
    private bool ExportCancelledByUser(CancellationTokenSource cts, string what)
    {
        if (ReferenceEquals(_exportCancelledByDisconnect, cts))
        {
            _exportCancelledByDisconnect = null;
            _log.Info($"{what} cancelled: the game disconnected");
            return false;
        }
        _log.Info($"{what} cancelled by user");
        return true;
    }

    // Two thin commands feed the Export CSX dropdown (LiveWalkerPanel.axaml): the legacy
    // Pre-CE-7.7 byte form and the CE 7.7+ Binary (bit-switch) form. Both delegate to one core.
    [RelayCommand]
    private Task ExportCsxPre77Async() => ExportCsxCoreAsync(CsxFormat.PreCe77);

    [RelayCommand]
    private Task ExportCsx77Async() => ExportCsxCoreAsync(CsxFormat.Ce77Plus);

    /// <summary>
    /// [AOBM-DISSECT-INJECT] The CSX half: build the structure Export CSX would write straight in CE's Structure
    /// Dissect -- the CE 7.7+ form (the script falls back to a bit's byte on an older CE itself), translated to CE Lua
    /// by <see cref="CsxStructurePushGenerator"/> and pushed through the CE plugin, enabled at once so its answer
    /// says whether CE built it.
    /// </summary>
    [RelayCommand]
    private async Task PushCsxToCeAsync()
    {
        if (string.IsNullOrEmpty(CurrentAddress) || !HasData) return;
        if (IsExporting) return;   // an export is already running -- its Cancel button is showing
        if (RefuseWhileGridBehindSpine("Push to CE Structure Dissect")) return;   // [A4-NAV-BACKFIRST-GRAFT]
        if (_aobMaker == null || !_aobMaker.IsAvailable)
        {
            StatusText = AobMakerUnavailable.Text(_aobMaker);
            return;
        }
        var cts = _exportCts = new CancellationTokenSource();
        try
        {
            ClearStatus();
            IsLoading = true;
            IsExporting = true;
            var walkedBelow = new List<LiveFieldValue>();   // [CEXPORT-NESTED-TRUNC-NOTE]
            var csxNotes = CsxNotes;
            var csx = await CsxExportService.GenerateCsxAsync(
                _dump, CsxStructName(), Fields, arrayLimit: ArrayLimit, drilldownDepth: CsxDrilldownDepth,
                format: CsxFormat.Ce77Plus, ceStringLength: CeStringLength, resolvedFieldsOut: walkedBelow,
                headerNotes: csxNotes, ct: cts.Token);
            var push = CsxStructurePushGenerator.Generate(csx);
            var result = await _aobMaker.CreateAAScriptDetailedAsync(
                CsxStructurePushGenerator.RecordPrefix + push.RootName, push.Script, autoActivate: true,
                group: CeInjectScriptGenerator.RecordGroup);
            ApplyAobMakerProbe(_aobMaker.IsAvailable);
            var (text, isError) = AobMakerActions.StructPushText(result, push);
            if (isError)
            {
                SetError(text);
            }
            else
            {
                // The same truncation note Export CSX gives: a container clipped by the Array Limit is part-built.
                var limitWarn = BuildContainerLimitWarning(Fields, ArrayLimit, nested: walkedBelow);
                StatusText = limitWarn != null ? string.Join(' ', text, limitWarn) : text;
            }
            _log.Info($"[AOBM-DISSECT-INJECT] structure push '{push.RootName}' ({push.Structures} structures, " +
                      $"{push.Elements} elements, {push.Script.Length} chars): created={result.Created}, " +
                      $"activated={result.Activated?.ToString() ?? "unknown"}, timedOut={result.TimedOut}" +
                      (result.Message != null ? $" ({result.Message})" : ""));
        }
        catch (OperationCanceledException) when (cts.IsCancellationRequested)
        {
            // [CSX-PUSH-DISCONNECT-LOG] The resolve runs on the export token a disconnect cancels too, so ask who did.
            StatusText = "";
            ExportCancelledByUser(cts, "[AOBM-DISSECT-INJECT] structure push");
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error("[AOBM-DISSECT-INJECT] structure push failed", ex);
        }
        finally
        {
            IsLoading = false;
            IsExporting = false;
            if (ReferenceEquals(_exportCts, cts)) _exportCts = null;
            cts.Dispose();
        }
    }

    /// <summary>The structure name Export CSX and the push share: "Class_Object", or the class alone, made safe
    /// for a file name and an XML attribute.</summary>
    private string CsxStructName()
    {
        var structName = !string.IsNullOrEmpty(CurrentObjectName)
            ? $"{CurrentClassName}_{CurrentObjectName}".Replace(" ", "_")
            : CurrentClassName.Replace(" ", "_");
        return structName.Replace("<", "").Replace(">", "").Replace("\"", "");
    }

    private async Task ExportCsxCoreAsync(CsxFormat format)
    {
        if (string.IsNullOrEmpty(CurrentAddress) || !HasData) return;
        if (IsExporting) return;   // an export is already running — its Cancel button is showing
        if (RefuseWhileGridBehindSpine("CSX export")) return;   // [A4-NAV-BACKFIRST-GRAFT]

        // The CTS is created only AFTER the save dialog, so cancel covers the abortable
        // resolve/write work — not the interactive dialog (which has its own cancel).
        CancellationTokenSource? cts = null;
        try
        {
            ClearStatus();

            // "ClassName_ObjectName" or "ClassName", the name the structure push uses too
            var structName = CsxStructName();
            // Sanitize for file system: remove invalid chars
            var safeFileName = string.Join("_",
                structName.Split(Path.GetInvalidFileNameChars(), StringSplitOptions.RemoveEmptyEntries));

            // Show save-file dialog; user picks folder + file name
            var filePath = await _platform.ShowSaveFileDialogAsync(
                safeFileName, "CE Structure Dissect (*.CSX)", ".CSX");
            if (string.IsNullOrEmpty(filePath)) return; // user cancelled the save dialog

            cts = _exportCts = new CancellationTokenSource();
            IsLoading = true;
            IsExporting = true;
            StatusText = CsxDrilldownDepth > 0 ? "Resolving struct + pointer fields..." : "Resolving struct fields...";
            var walkedBelow = new List<LiveFieldValue>();   // [CEXPORT-NESTED-TRUNC-NOTE]
            var csxNotes = CsxNotes;
            var csx = await CsxExportService.GenerateCsxAsync(
                _dump, structName, Fields, arrayLimit: ArrayLimit, drilldownDepth: CsxDrilldownDepth,
                // [CSX-STRCHILD-BYTESIZE] the same String Len the CE XML exports use
                format: format, ceStringLength: CeStringLength, resolvedFieldsOut: walkedBelow,
                headerNotes: csxNotes, ct: cts.Token);

            // Write to file (overwrite if exists — user already confirmed via dialog). No
            // token here on purpose: cancel aborts the slow resolve above; once we have the
            // full CSX we let the quick write finish so a completed export is never truncated.
            await File.WriteAllTextAsync(filePath, csx);

            // Surface a truncation note so a partial export (a container clipped by
            // ArrayLimit) doesn't silently read as complete — same note Copy CE XML shows.
            var limitWarn = BuildContainerLimitWarning(Fields, ArrayLimit, nested: walkedBelow);
            StatusText = limitWarn ?? "";
            var formatLabel = format == CsxFormat.Ce77Plus ? "CE 7.7+ Binary" : "Pre-CE 7.7";
            _log.Info($"CSX ({formatLabel}) exported to {filePath} for {CurrentClassName}"
                + (limitWarn != null ? $" ({limitWarn})" : ""));
        }
        catch (OperationCanceledException) when (cts is { IsCancellationRequested: true })
        {
            // Cancelled through our token during the resolve — not an error (ExportCancelledByUser
            // says by whom). No file was written (the OCE unwinds before WriteAllTextAsync), so
            // nothing partial is left behind.
            if (ExportCancelledByUser(cts, "CSX export")) StatusText = "Export cancelled.";
        }
        catch (UnauthorizedAccessException)
        {
            StatusText = "";
            SetError("Cannot write to the selected location — access denied.");
            _log.Error("CSX export failed: access denied");
        }
        catch (Exception ex)
        {
            StatusText = "";
            SetError(ex);
            _log.Error("Failed to export CSX", ex);
        }
        finally
        {
            IsLoading = false;
            // Only touch the export flag/CTS if we actually started one (past the dialog).
            if (cts != null)
            {
                IsExporting = false;
                if (ReferenceEquals(_exportCts, cts)) _exportCts = null;
                cts.Dispose();
            }
        }
    }

    [RelayCommand]
    private async Task ExportCeFieldXmlAsync()
    {
        // Use the multi-selection snapshot; fall back to SelectedField for
        // robustness if SelectionChanged hasn't synced yet (e.g. when the
        // command fires programmatically right after a single-row selection).
        var selectedSnapshot = _selectedFieldsSnapshot.Count > 0
            ? new List<LiveFieldValue>(_selectedFieldsSnapshot)
            : (SelectedField != null ? new List<LiveFieldValue> { SelectedField } : new List<LiveFieldValue>());

        if (selectedSnapshot.Count == 0 || string.IsNullOrEmpty(CurrentAddress) || Breadcrumbs.Count == 0) return;
        if (RefuseWhileGridBehindSpine("Copy CE Field")) return;   // [A4-NAV-BACKFIRST-GRAFT]
        if (RefuseOnDefinitionView(ExportCeFieldButtonLabel)) return;

        // Record what this heavy operation costs the DLL dispatcher. Automatic
        // rather than a measurement session: the evidence then accumulates from
        // real use instead of only the scenario somebody thought to test. Degrades
        // to a no-op when not connected; never affects the operation.
        //
        // AFTER the early return, like ExportCeXmlAsync above — opening it first would spend
        // two get_diagnostics round-trips and file a "Copy CE Field" sample every time the
        // command fires with nothing selected.
        await using var _perf = await Services.DiagnosticsProbe.BeginAsync(_dump, _log, "Copy CE Field");
        if (IsExporting) return;   // an export is already running — its Cancel button is showing

        // Guessed ("Guess?") fields export only when the user explicitly focuses
        // guessed field(s) — i.e. the whole selection is guessed. A mixed or reflected
        // selection (and Copy CE XML / container exports) drops guessed rows so a bulk
        // export never silently dumps speculative guesses. Guessed fields are always
        // scalar leaves, so an all-guessed selection has no children to recurse into.
        bool includeGuessed = selectedSnapshot.All(f => f.IsGuessed);

        var cts = _exportCts = new CancellationTokenSource();
        try
        {
            ClearStatus();
            IsLoading = true;
            IsExporting = true;

            // Collapse consecutive duplicate crumbs FIRST (before the container
            // split below), so a redundant trailing container crumb — e.g. a
            // Locate-in-GWorld path-synthetic SpawnedAttributes(C) followed by the
            // user re-entering that same container — doesn't leave one copy in the
            // spine while the other becomes the field (which double-derefs the array
            // field offset). The later duplicate is kept (it carries the live
            // ContainerField needed by FilterContainerToElement).
            var dedupedBc = CeXmlExportService.DedupeConsecutiveBreadcrumbs(Breadcrumbs);

            // Container view: strip container breadcrumb, build ONE filtered
            // ContainerField containing all selected elements (preserves CE's
            // hierarchical structure — header + nested elements under same
            // pointer chain — instead of N detached top-level entries).
            var lastBc = dedupedBc[^1];
            var isContainerView = lastBc.IsContainerView && lastBc.ContainerField != null;

            IReadOnlyList<BreadcrumbItem> breadcrumbsForXml;
            List<LiveFieldValue> fieldsForXml;
            bool elementsChosen = false;   // [LEAD-DT-EXPORT-64ROWS] a container cut to the selection is not "cut short"

            // Struct-array elements: in the array container view each element row is a
            // StructProperty navigation (StructDataAddr = element address, StructClassAddr =
            // element UScriptStruct). The shallow read_array_elements preview only carries
            // scalar/pointer sub-fields, so the FilterContainerToElement path below would drop
            // nested struct/map fields. Instead keep the array breadcrumb (its Offsets=[0]
            // derefs TArray::Data) and export the selected element rows AS struct fields, so
            // ResolveStructFieldsAsync re-walks each element in full — nested structs/maps
            // expand exactly like drilling into the element.
            bool isStructElementSelection = isContainerView
                && lastBc.ContainerField!.ArrayInnerType == "StructProperty"
                && !string.IsNullOrEmpty(lastBc.ContainerField.ArrayStructClassAddr)
                && selectedSnapshot.Count > 0
                && selectedSnapshot.All(f => f.TypeName == "StructProperty"
                                             && !string.IsNullOrEmpty(f.StructDataAddr));

            if (isStructElementSelection)
            {
                breadcrumbsForXml = dedupedBc;
                fieldsForXml = selectedSnapshot;
            }
            else if (isContainerView)
            {
                breadcrumbsForXml = dedupedBc.Take(dedupedBc.Count - 1).ToList();
                var exported = FilterContainerToElement(lastBc.ContainerField!, selectedSnapshot);
                fieldsForXml = new List<LiveFieldValue> { exported };
                // It hands back the whole container when no selected row names an element. A selection of every loaded
                // element is no choice to leave the rest out either: the rest were never read.
                elementsChosen = LoadedElementCount(exported) < LoadedElementCount(lastBc.ContainerField!);
            }
            else
            {
                breadcrumbsForXml = dedupedBc;
                fieldsForXml = selectedSnapshot;
            }

            var fieldsForWarning = fieldsForXml;   // as in Copy CE XML
            fieldsForXml = FixedArrays.Expand(fieldsForXml);

            // Same re-anchor as Copy CE XML — see the comment there. Both entry points do
            // it because both feed the generator, and AnchorAtLastUnchainableHop is
            // idempotent, so a spine that is already anchored passes through untouched.
            // [A4-PARENT-CRUMB-VTABLE] Collapse cycles FIRST, then anchor. A Parent detour to an
            // Outer off the spine (a -1 hop) that drills back onto the spine makes a cycle;
            // anchoring first would cut at the -1 before the collapse could remove it, turning a
            // restart-stable GWorld chain into a session-only address. A cycle
            // collapse is always sound (it keeps a real prefix to the first occurrence of an
            // address), and the generators' own CleanBreadcrumbs is then a no-op. The note and the
            // log compare against the CLEANED spine, or a plain cycle collapse would read as a
            // re-anchor.
            var cleanedForXml = CeXmlExportService.CleanBreadcrumbs(breadcrumbsForXml);
            var reanchoredForXml = CeXmlExportService.AnchorAtLastUnchainableHop(cleanedForXml);
            var reanchorWarn = ReanchorNote(cleanedForXml, reanchoredForXml);
            LogReanchor(cleanedForXml, reanchoredForXml);
            breadcrumbsForXml = reanchoredForXml;

            var fieldSummary = selectedSnapshot.Count == 1
                ? $"field={selectedSnapshot[0].Name}"
                : $"fields={selectedSnapshot.Count}({string.Join(",", selectedSnapshot.Take(5).Select(f => f.Name))}{(selectedSnapshot.Count > 5 ? "…" : "")})";
            _log.Info($"CEFieldXML export: {fieldSummary} containerView={isContainerView} bcCount={breadcrumbsForXml.Count} | BC={FormatBreadcrumbTrace()}");

            // Pre-check CleanBreadcrumbs to log any cycle removals
            var cleaned = CeXmlExportService.CleanBreadcrumbs(breadcrumbsForXml);
            if (cleaned.Count != breadcrumbsForXml.Count)
            {
                _log.Info($"CEFieldXML CleanBC: {breadcrumbsForXml.Count}→{cleaned.Count} removed={breadcrumbsForXml.Count - cleaned.Count}");
                for (int i = 0; i < cleaned.Count; i++)
                {
                    var bc = cleaned[i];
                    var flags = bc.IsContainerView ? "C" : bc.IsHandleHop ? "H" : bc.IsPointerDeref ? "P" : "S";
                    _log.Info($"  [{i}] {bc.FieldName ?? bc.Label} ({flags}) off={FormatCrumbOffset(bc.FieldOffset)} addr={bc.Address}");
                }
            }

            // Unified drilldown resolve (docs/ce-export-drilldown-spec.md Phase A) —
            // structs + pointers + container element values (Map/Set/struct-array
            // struct/object values), recursively to CsxDrilldownDepth.
            StatusText = CsxDrilldownDepth > 0
                ? "Resolving struct + pointer + container fields..."
                : "Resolving struct fields...";
            var resolvedStructs = new Dictionary<string, List<LiveFieldValue>>(StringComparer.Ordinal);
            var resolvedInstances = new Dictionary<string, List<LiveFieldValue>>(StringComparer.Ordinal);
            int lastShown = 0;
            // [CEXPORT-ENUMNAMES-NOTE] The resolve's own walks may be the first to meet an enum, and so the latch.
            using var latchWatch = CeXmlExportService.WatchEnumNamesLatch(out var latchSeen);
            await CeXmlExportService.ResolveDrilldownAsync(
                _dump, fieldsForXml, resolvedStructs, resolvedInstances,
                depth: CsxDrilldownDepth, arrayLimit: ArrayLimit,
                onWalk: () =>
                {
                    // Live indicator: objects (structs + pointer targets) resolved so far,
                    // throttled so a deep/wide map doesn't spam the bound StatusText.
                    int n = resolvedStructs.Count + resolvedInstances.Count;
                    if (n - lastShown >= 16) { lastShown = n; StatusText = $"Resolving… {n} objects"; }
                },
                // Lean payload: this resolve feeds a CE XML export, which reads
                // structure (name/offset/type/drill-down) and never a live VALUE.
                // Fewer bytes on the pipe and less UI parsing (multipipe-eval.md 10.6), which
                // batching cannot save.
                lean: true,
                ct: cts.Token);

            var rootBc = breadcrumbsForXml[0];

            // Same GWorld-root guard as ExportCeXmlAsync
            var isGWorldRoot = rootBc.FieldName == "GWorld";
            var useAob = UseAobSymbol && isGWorldRoot && !string.IsNullOrEmpty(_engineState?.GWorldAob);
            // [AOBM-EXPORT-SYM-REST] No AOB, but the game exports GWorld: root the table at that CE symbol instead,
            // DEREFERENCED. The address root is the UWorld object (the GWorld crumb's Address); the export names the
            // slot holding it, so [GWorld] is the same object -- a root at GWorld reads every child one level short.
            var exportRoot = UseAobSymbol && isGWorldRoot && !useAob && GWorldExportSymbol.Length > 0
                ? $"[{GWorldExportSymbol}]" : "";
            if (UseAobSymbol && !isGWorldRoot)
                _log.Info("CEFieldXML: AOB requested but root is not GWorld — falling back to direct address");

            // [COPYFIELD-CHOSEN-ITEMS] Items chosen out of a container are copied alone: a padded row at another slot
            // would be an item the user left out, not room for a new one. A struct array's chosen items are written as
            // structs of their own, where the generator would take what they hold for a selected container.
            bool pad = !elementsChosen && !isStructElementSelection;
            int padRows = pad ? FabricateArrayCount : 0;
            bool padByLiveCount = pad && FabricateByLiveCount;

            StatusText = "Generating CE Field XML...";
            _enumNamesFailed |= latchSeen.Value;
            var exportNotes = ExportNotes(fieldsForXml.Concat(resolvedStructs.Values.Concat(resolvedInstances.Values).SelectMany(v => v)));
            string xml;
            if (useAob)
            {
                xml = CeXmlExportService.GenerateAobWrappedXml(
                    rootBc.Label, breadcrumbsForXml, fieldsForXml,
                    _engineState!.GWorldAob, _engineState.GWorldAobPos, _engineState.GWorldAobLen,
                    _engineState.CeModuleName,
                    resolvedStructs,
                    collapsePointerNodes: CollapsePointerNodes,
                    maxDropDownEntries: DropDownLimit,
                    ceStringLength: CeStringLength,
                    ceEditableStrings: CeEditableStrings,
                    ceFindEntries: CeFindEntries,
                    ceFindSkipFlatUpTo: CeFindSkipFlatUpTo,
                    resolvedInstances: resolvedInstances,
                    flattenChain: CollapseChain,
                    includeGuessed: includeGuessed,
                    fabricateArrayCount: padRows,
                    fabricateByLiveCount: padByLiveCount,
                    descShowOffset: DescShowOffset,
                    descShowType: DescShowType,
                    dedupShared: DedupSharedObjects,
                    excludeSystemComponents: ExcludeSystemComponents,
                    flattenGasAttributes: FlattenGasAttributes,
                    flattenLeafStructs: FlattenLeafStructs,
                    flattenLeafRecords: FlattenLeafRecords,
                    altColorEnabled: FlattenColorEnabled,
                    altRowColorEvenRgb: FlattenColorEven,
                    altRowColorOddRgb: FlattenColorOdd,
                    collapseLeafPointers: CollapseLeafPointers,
                    collapseLeafMaxFields: CollapseLeafMaxFields,
                    headerNotes: exportNotes);
            }
            else
            {
                var rootAddress = exportRoot.Length > 0 ? exportRoot : AddressHelper.FormatAddress(
                    rootBc.Address, _engineState?.CeModuleName, _engineState?.ModuleBase, AddrFormat);
                xml = CeXmlExportService.GenerateHierarchicalXml(
                    rootAddress, rootBc.Label, breadcrumbsForXml, fieldsForXml, resolvedStructs,
                    collapsePointerNodes: CollapsePointerNodes,
                    maxDropDownEntries: DropDownLimit,
                    ceStringLength: CeStringLength,
                    ceEditableStrings: CeEditableStrings,
                    ceFindEntries: CeFindEntries,
                    ceFindSkipFlatUpTo: CeFindSkipFlatUpTo,
                    resolvedInstances: resolvedInstances,
                    flattenChain: CollapseChain,
                    includeGuessed: includeGuessed,
                    fabricateArrayCount: padRows,
                    fabricateByLiveCount: padByLiveCount,
                    descShowOffset: DescShowOffset,
                    descShowType: DescShowType,
                    dedupShared: DedupSharedObjects,
                    excludeSystemComponents: ExcludeSystemComponents,
                    flattenGasAttributes: FlattenGasAttributes,
                    flattenLeafStructs: FlattenLeafStructs,
                    flattenLeafRecords: FlattenLeafRecords,
                    altColorEnabled: FlattenColorEnabled,
                    altRowColorEvenRgb: FlattenColorEven,
                    altRowColorOddRgb: FlattenColorOdd,
                    collapseLeafPointers: CollapseLeafPointers,
                    collapseLeafMaxFields: CollapseLeafMaxFields,
                    headerNotes: exportNotes);
            }

            if (!await Helpers.ClipboardDelivery.TryAsync(_platform, xml))
            {
                // The status below counts objects and XML lines from what was BUILT, not
                // from what arrived, so it reads identically over a clipboard that never
                // took the write.
                StatusText = "";
                SetError(Helpers.ClipboardDelivery.FailureText("the CE XML"));
                _log.Warn($"CE XML for {CurrentClassName} was built ({xml.Length} chars) but " +
                          "the clipboard refused the write");
                return;
            }
            var limitWarn = BuildContainerLimitWarning(fieldsForWarning, ArrayLimit, elementsChosen,
                nested: resolvedStructs.Values.Concat(resolvedInstances.Values).SelectMany(v => v));
            var aobFallbackWarn = (UseAobSymbol && !isGWorldRoot) ? "AOB skipped (no GWorld path)" : null;
            // Final indicator: objects (structs + pointer targets) walked + XML line count.
            int objCount = resolvedStructs.Count + resolvedInstances.Count;
            int lineCount = xml.Count(c => c == '\n') + 1;
            var statusExtra = ExportStatusExtra(aobFallbackWarn, limitWarn);
            // Both can hold: padding up to its half of the guard can leave too little for what comes after it.
            var truncWarn = (CeXmlExportService.LastExportTruncated ? " " + Res.Get("str.LiveWalker.FieldExportTruncated") : "")
                + (CeXmlExportService.LastExportLeftOutPads ? " " + Res.Get("str.LiveWalker.FieldExportPadsLeftOut") : "");
            var sysWarn = CeXmlExportService.LastSystemFieldsSkipped > 0
                ? $" {CeXmlExportService.LastSystemFieldsSkipped} system fields hidden"
                : "";
            StatusText = $"Copied: {objCount} objects, {lineCount} XML lines.{statusExtra}{truncWarn}{sysWarn}{reanchorWarn}"
                       + CeXmlExportService.EnumNamesStatus(exportNotes);
            _log.Info($"CE Field XML copied: {selectedSnapshot.Count} field(s) (AOB={useAob}, includeGuessed={includeGuessed}, " +
                $"descOffset={DescShowOffset}, descType={DescShowType}, " +
                $"{resolvedInstances.Count} pointer targets resolved at depth={CsxDrilldownDepth})");
        }
        catch (OperationCanceledException) when (cts.IsCancellationRequested)
        {
            // Cancelled through our token — not an error (ExportCancelledByUser says by whom); leave
            // the clipboard untouched. The token guard matters: a bare OCE that is NOT from our
            // token (e.g. PipeClient's "Pipe disconnected during send") must fall through to the
            // generic handler so a real mid-export disconnect isn't mislabeled as a user cancellation.
            if (ExportCancelledByUser(cts, "CE Field XML export")) StatusText = "Export cancelled.";
        }
        catch (Exception ex)
        {
            StatusText = "";
            SetError(ex);
            _log.Error("Failed to export CE Field XML", ex);
        }
        finally
        {
            IsLoading = false;
            IsExporting = false;
            if (ReferenceEquals(_exportCts, cts)) _exportCts = null;
            cts.Dispose();
        }
    }

    /// <summary>
    /// Direct-push variant of Copy CE Field: instead of generating CE XML to the clipboard,
    /// push each selected field straight into CE's address list as a typed memory record via
    /// the AOBMaker plugin (the multi-select batch form of the per-row +CE button). This is a
    /// FLAT push — one top-level record per selected field, typed via
    /// <see cref="CeXmlExportService.MapFieldToCeRecordType"/>. It intentionally does NOT
    /// reproduce the hierarchical pointer-chain / container-element structure that
    /// <see cref="ExportCeFieldXmlAsync"/> builds for the clipboard; use Copy CE Field for that.
    /// </summary>
    [RelayCommand]
    private async Task PushCeFieldToCeAsync()
    {
        if (_aobMaker == null) return;
        if (RefuseOnDefinitionView(PushCeFieldLabel)) return;

        // Same selection source as ExportCeFieldXmlAsync (snapshot, falling back to the
        // single selected row if SelectionChanged hasn't synced yet).
        var selected = _selectedFieldsSnapshot.Count > 0
            ? new List<LiveFieldValue>(_selectedFieldsSnapshot)
            : (SelectedField != null ? new List<LiveFieldValue> { SelectedField } : new List<LiveFieldValue>());
        if (selected.Count == 0)
        {
            StatusText = "No fields selected";
            return;
        }

        try
        {
            ClearStatus();
            int ok = 0, fail = 0, skipped = 0, degraded = 0;
            foreach (var field in FixedArrays.Expand(selected))
            {
                // Fields without a resolved address (e.g. container/struct headers) can't
                // become a flat record — skip rather than push a bogus address.
                if (HasNoRowAddress(field)) { skipped++; continue; }

                var t = CeXmlExportService.MapFieldToCeRecordType(field, DropDownLimit);
                // [A4-PUSHCE-UNPADDED] PayloadAddress, as the per-row +CE and HEX already do: on a checked build a
                // delegate's bytes start past an 8-byte access detector that reads 0. See LiveFieldValue.PayloadAddress.
                // [AOBM-PLUSCE-FIDELITY] The shared push: a bit-field bool or an FString goes through the record tree.
                var push = await AobMakerActions.PushRecordAsync(_aobMaker,
                    Services.PackedLayoutNotice.RecordNamePrefix + field.Name, field.PayloadAddress, t,
                    CeStringLength, _log);
                if (push.Degraded) degraded++;
                if (push.Added)
                {
                    ok++;
                }
                else
                {
                    fail++;
                    // If the bridge lost the pipe (CE closed mid-batch) stop now rather than
                    // eating one 2 s connect timeout per remaining field.
                    if (!_aobMaker.IsAvailable) break;
                }
            }

            ApplyAobMakerProbe(_aobMaker.IsAvailable);
            if (!_aobMaker.IsAvailable && ok == 0)
            {
                StatusText = AobMakerUnavailable.Text(_aobMaker);   // [W1-PIPEBUSY-STATUS] busy ≠ "open CE"
            }
            else
            {
                var extra = (fail > 0 ? $", {fail} failed" : "") + (skipped > 0 ? $", {skipped} skipped" : "");
                var fallback = AobMakerActions.DegradedCountText(degraded);
                StatusText = $"Added to CE: {ok} record(s){extra}" + (fallback.Length > 0 ? " — " + fallback : "");
            }
            _log.Info($"CE Field push: {ok} added, {fail} failed, {skipped} skipped (of {selected.Count} selected)");
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error("Failed to push CE Field records to CE", ex);
        }
    }

    /// <summary>
    /// Compute CE-compatible "Module.exe"+RVA string from an absolute address.
    /// </summary>
    private string ComputeModuleRva(string hexAddr)
    {
        var addr = Convert.ToUInt64(hexAddr.Replace("0x", "").Replace("0X", ""), 16);
        var moduleBase = Convert.ToUInt64(_engineState!.ModuleBase.Replace("0x", "").Replace("0X", ""), 16);
        var rva = addr - moduleBase;
        return $"\"{_engineState.CeModuleName}\"+{rva:X}";
    }

    [RelayCommand]
    private async Task GenerateCeAAScriptAsync()
    {
        // Not refused on a definition view: it reads no row, it registers a symbol at the object's own address.
        if (string.IsNullOrEmpty(CurrentAddress)) return;

        try
        {
            ClearStatus();
            // Sanitize to a valid CE symbol / XML token — container leaves carry
            // class names like "Array<int>" / "Map<FName, int>" whose < > , would
            // otherwise corrupt the <Description> XML and the registerSymbol name.
            var symbolName = SanitizeCeSymbol(CurrentClassName);

            var (xml, note) = BuildAaScript(symbolName);

            // When the AOBMaker plugin is reachable, push the AA script straight into
            // CE's address list (same one-click handoff as the per-field +CE buttons)
            // instead of only copying XML to the clipboard. CreateAAScript wants the
            // raw assembler body — the un-escaped text inside <AssemblerScript> — not
            // the XML wrapper. autoActivate:false matches clipboard semantics: the
            // entry lands in the list disabled; the user ticks it to register the
            // symbol (and, on a GWorld-walked script, run the walk).
            bool wasAvailable = _aobMaker?.IsAvailable ?? false;
            bool sentToCe = false;
            if (_aobMaker != null && wasAvailable)
            {
                var script = CeXmlExportService.ExtractAssemblerScript(xml);
                if (!string.IsNullOrEmpty(script))
                    sentToCe = await _aobMaker.CreateAAScriptAsync(
                        $"\"{symbolName}\"", script, autoActivate: false);
                ApplyAobMakerProbe(_aobMaker.IsAvailable);
            }

            if (sentToCe)
            {
                StatusText = $"AA script added to CE address list — {note} (tick it to register the symbol)";
                _log.Info($"CE AA script pushed to CE for {CurrentClassName} — {note}");
            }
            else
            {
                if (!await Helpers.ClipboardDelivery.TryAsync(_platform, xml))
                {
                    // This IS the fallback — CE was unreachable, so the clipboard is the
                    // only delivery channel left. Claiming it worked leaves the user
                    // pasting an older AA script into CE.
                    SetError(Helpers.ClipboardDelivery.FailureText("the CE AA script"));
                    _log.Warn($"CE AA script for {CurrentClassName} could not be delivered — " +
                              $"AOBMaker unavailable AND the clipboard refused the write — {note}");
                    return;
                }
                StatusText = wasAvailable
                    ? $"⚠ AOBMaker pipe broke (CE closed?) — CE AA script copied to clipboard — {note}"
                    : $"CE AA script copied — {note}";
                _log.Info($"CE AA script copied for {CurrentClassName} — {note}");
            }
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error("Failed to generate CE AA script", ex);
        }
    }

    /// <summary>
    /// Build the "Copy CE AA Script" output. When the live path is rooted at
    /// GWorld and forward-walkable, emit a RESTART-STABLE script that walks
    /// GWorld → … → this object at enable time — AOB-anchored when GWorld itself
    /// came from an AOB scan (UseAobSymbol + a known GWorld AOB), export-anchored when
    /// the game exports GWorld (UseAobSymbol + no AOB, [AOBM-EXPORT-SYM-REST]), otherwise a
    /// hardcoded GWorld base the user updates after a restart. Any other path
    /// keeps the legacy hardcoded absolute address (dies on ASLR, but is all we
    /// can do off a non-GWorld root). Returns the XML + a one-line status note.
    /// </summary>
    private (string xml, string note) BuildAaScript(string symbolName)
    {
        var spine = CeXmlExportService.CleanBreadcrumbs(
            CeXmlExportService.DedupeConsecutiveBreadcrumbs(Breadcrumbs));
        // [LW-CONTAINER-VIEW-CLASSNAME-ACTIONS] A container view stands for its owner, as the header and the legacy
        // branch below do. Its crumb's Address IS the owner, but walking the crumb dereferences the container's data
        // pointer, so a walk ending on it registered the element buffer. Cut after cleaning: the dedupe can merge a
        // path-synthetic container crumb with a re-entered copy of it, and a cut before that would leave one at the end.
        if (spine.Count > 1 && spine[^1].IsContainerView)
            spine = spine.Take(spine.Count - 1).ToList();

        // Gate: rooted at the synthetic GWorld crumb, every later crumb is a real
        // forward pointer (a WorldLevel back-reference recovery hop carries
        // FieldOffset -1, and a weak-pointer or delegate-binding hop holds an object
        // index; neither can be reproduced by a forward walk), and the
        // spine actually lands on the object we're about to register.
        bool gworldWalkable =
            spine.Count > 0
            && spine[0].FieldName == "GWorld"
            && spine.Skip(1).All(bc => !CeXmlExportService.IsUnchainableHop(bc))
            && AddressesEqual(spine[^1].Address, CurrentAddress);

        if (gworldWalkable)
        {
            // Respect the AOB checkbox (same condition as Copy CE Field's useAob):
            // unchecked → hardcoded GWorld base even when an AOB is available.
            var useAob = UseAobSymbol && !string.IsNullOrEmpty(_engineState?.GWorldAob);
            if (!useAob && UseAobSymbol && GWorldExportSymbol.Length > 0)
            {
                return (CeXmlExportService.GenerateGWorldWalkedSymbolXml(
                            symbolName, spine, useAob: false, aob: "", aobPos: 0, aobLen: 0,
                            gworldSlotAddr: "", gworldExport: GWorldExportSymbol),
                        "GWorld export walk (restart-stable)");
            }
            if (useAob)
            {
                return (CeXmlExportService.GenerateGWorldWalkedSymbolXml(
                            symbolName, spine, useAob: true,
                            _engineState!.GWorldAob, _engineState.GWorldAobPos, _engineState.GWorldAobLen,
                            gworldSlotAddr: ""),
                        "GWorld AOB walk (restart-stable)");
            }
            if (_engineState != null && _engineState.HasGWorld)
            {
                return (CeXmlExportService.GenerateGWorldWalkedSymbolXml(
                            symbolName, spine, useAob: false,
                            aob: "", aobPos: 0, aobLen: 0,
                            gworldSlotAddr: _engineState.GWorldAddr),
                        "GWorld hardcoded-base walk — update the GWorld value after a restart");
            }
        }

        // Legacy hardcoded address. Distinguish "root isn't GWorld" from "GWorld
        // root but the spine can't be forward-walked" (a WorldLevel -1 hop, a
        // spine that doesn't land on the object, or no resolvable GWorld base) so
        // the status line isn't misleading.
        var note = (spine.Count > 0 && spine[0].FieldName == "GWorld")
            ? "hardcoded address (GWorld path not forward-walkable)"
            : "hardcoded address (not a GWorld-rooted path)";
        var formattedAddr = AddressHelper.FormatAddress(
            CurrentAddress, _engineState?.CeModuleName, _engineState?.ModuleBase, AddrFormat);
        return (CeXmlExportService.GenerateRegisterSymbolXml(symbolName, formattedAddr), note);
    }

    /// <summary>Compare two CE address strings for equality, tolerant of
    /// 0x-prefix and hex-digit casing. Returns false if either fails to parse.</summary>
    private static bool AddressesEqual(string a, string b)
        => AddressHelper.TryNormalizeAddress(a, null, out var na)
           && AddressHelper.TryNormalizeAddress(b, null, out var nb)
           && string.Equals(na, nb, StringComparison.OrdinalIgnoreCase);

    /// <summary>Reduce a class name to a valid CE symbol / XML token: every char
    /// that isn't a letter, digit, or underscore becomes '_' (so container names
    /// like "Array&lt;int&gt;" / "Map&lt;FName, int&gt;" can't corrupt the XML or the
    /// registerSymbol name). Falls back to "UE5_Symbol" when nothing survives.</summary>
    private static string SanitizeCeSymbol(string? name)
    {
        if (string.IsNullOrEmpty(name)) return "UE5_Symbol";
        var chars = name.Select(c => char.IsLetterOrDigit(c) || c == '_' ? c : '_').ToArray();
        var s = new string(chars).Trim('_');
        return string.IsNullOrEmpty(s) ? "UE5_Symbol" : s;
    }

    [RelayCommand]
    private async Task ExportSdkHeaderAsync()
    {
        if (string.IsNullOrEmpty(CurrentAddress) || !HasData) return;

        try
        {
            ClearStatus();

            var structName = !string.IsNullOrEmpty(CurrentObjectName)
                ? $"{CurrentClassName}_{CurrentObjectName}".Replace(" ", "_")
                : CurrentClassName.Replace(" ", "_");
            structName = structName.Replace("<", "").Replace(">", "").Replace("\"", "");
            var safeFileName = string.Join("_",
                structName.Split(Path.GetInvalidFileNameChars(), StringSplitOptions.RemoveEmptyEntries));

            var filePath = await _platform.ShowSaveFileDialogAsync(
                safeFileName, "C++ Header (*.h)", ".h");
            if (string.IsNullOrEmpty(filePath)) return;

            IsLoading = true;
            StatusText = "Generating SDK header...";

            // [SDK-LIVE-VALUE-TYPES] A header declares TYPES, and the rows on screen hold VALUES: an
            // enum's value name, a pointer's runtime class. So the class is walked -- a struct view's
            // crumb carries its struct, an object view's class is _currentClassAddr -- and its
            // declared rows are exported, super and own-property boundary included.
            // The walk must be the class on screen, and on a view rendered without a walk
            // _currentClassAddr is not: a container or DataTable view keeps its OWNER's class there
            // under a class name of its own. The name check below catches that. Anything else falls
            // back to the live rows, which do not lend a value to a type.
            var classAddr = Breadcrumbs.Count > 0 && !string.IsNullOrEmpty(Breadcrumbs[^1].ClassAddr)
                ? Breadcrumbs[^1].ClassAddr
                : _currentClassAddr;
            ClassInfoModel? schema = null;
            if (!string.IsNullOrEmpty(classAddr))
            {
                try
                {
                    var walked = await _dump.WalkClassAsync(classAddr);
                    if (!string.IsNullOrEmpty(walked.Name)
                        && string.Equals(walked.Name, CurrentClassName, StringComparison.Ordinal))
                        schema = walked;
                }
                catch (Exception ex) when (ex is not OperationCanceledException)
                {
                    _log.Warn($"SDK header export: walk_class {classAddr} failed ({ex.Message}); exporting the live rows");
                }
            }

            string header;
            if (schema is not null)
            {
                header = SdkExportService.GenerateClassHeaderFromSchema(schema);
            }
            else
            {
                // Estimate properties size from the last field end.
                var propsSize = 0;
                if (Fields.Count > 0)
                {
                    propsSize = Fields.Max(f => f.Offset + f.Size * f.FixedCount);
                }
                // A declaration names an array once, whether or not its values are listed below it.
                header = SdkExportService.GenerateClassHeader(CurrentClassName, "", propsSize,
                                                              Fields.Where(f => !f.IsFixedElement).ToList());
            }

            await File.WriteAllTextAsync(filePath, header);

            StatusText = "";
            _log.Info($"SDK header exported to {filePath} for {CurrentClassName}");
        }
        catch (UnauthorizedAccessException)
        {
            StatusText = "";
            SetError("Cannot write to the selected location — access denied.");
            _log.Error("SDK header export failed: access denied");
        }
        catch (Exception ex)
        {
            StatusText = "";
            SetError(ex);
            _log.Error("Failed to export SDK header", ex);
        }
        finally
        {
            IsLoading = false;
        }
    }

    /// <summary>The number of the newest refresh. Each step of a dragged slider starts one, and only the newest may
    /// write: two that both cleared the status line would each add their sentence to it.</summary>
    private int _refreshSeq;

    [RelayCommand]
    private async Task RefreshAsync()
    {
        if (string.IsNullOrEmpty(CurrentAddress)) return;

        // Re-check AOBMaker CE Plugin availability (detects CE start/close, cooldown-throttled)
        TryCheckAobMaker();

        // Snapshot address before async call — if user navigates while we're awaiting,
        // CurrentAddress will differ and we discard the stale result.
        var addressAtStart = CurrentAddress;
        var breadcrumbCountAtStart = Breadcrumbs.Count;
        // [A4-NAV-BACKFIRST-GRAFT] A spine swap can keep the address AND the count (a
        // re-rooted Back, a Forward spine step), so the crumb's identity is checked too.
        var crumbAtStart = CurrentCrumb;
        int refresh = ++_refreshSeq;
        bool Superseded() => refresh != _refreshSeq
                          || CurrentAddress != addressAtStart
                          || Breadcrumbs.Count != breadcrumbCountAtStart
                          || !ReferenceEquals(CurrentCrumb, crumbAtStart);

        // Remember the selected row so a refresh (manual or auto) lands back on
        // it instead of resetting to the top. UpdateDisplay either replaces the
        // field objects in-place (drops the selection binding) or fully rebuilds
        // (drops scroll too); restoring by name+offset covers both. Empty when
        // nothing is selected, so we never yank an un-selected list around.
        var keepFieldName   = SelectedField?.Name;
        var keepFieldOffset = SelectedField?.Offset ?? int.MinValue;

        // Hard deadline: if the DLL hangs walking a recycled/destroyed object,
        // cancel the pipe request instead of leaving IsLoading stuck forever.
        using var timeoutCts = new CancellationTokenSource(
            TimeSpan.FromMilliseconds(Constants.LiveWalkerRefreshTimeoutMs));
        var ct = timeoutCts.Token;

        try
        {
            ClearStatus();
            IsLoading = true;

            // If refreshing a container view, re-walk the parent instance and re-extract container data.
            // Path-synthetic container crumbs (from PathStepToBreadcrumbs) carry no live ContainerField,
            // so match by the crumb's own field name+offset in that case — otherwise refresh would skip
            // this branch and re-walk a stale address, reverting the re-hydrated container to a grid
            // (mirrors TryRepopulateSyntheticContainerAsync on the Back-nav side).
            if (Breadcrumbs.Count > 0 && Breadcrumbs[^1].IsContainerView)
            {
                var containerBc = Breadcrumbs[^1];

                // DataTable container: re-fetch rows directly
                if (containerBc.IsDataTableView)
                {
                    // [W4-BOOKMARK-DT] A DataTable crumb with NO rows is a bookmark whose
                    // guarded re-walk was rejected. Re-walking its address here would skip the row-struct
                    // guard and show whatever table sits there now. An in-session crumb always holds rows,
                    // and so does a bookmark whose re-walk was accepted, so this refuses nothing else.
                    if (containerBc.DataTableData == null)
                    {
                        StatusText = "This DataTable view did not restore: the DataTable at its saved address "
                                   + "is gone or has changed — nothing to refresh.";
                        return;
                    }
                    var dtResult = await ReadDataTableRowsAsync(containerBc.Address, ct: ct);
                    if (Superseded()) return;
                    containerBc.DataTableData = dtResult;
                    // [WALK-REFRESH-SCALAR-SHRINK] The crumb and the status line follow this reading, as the drill's
                    // did. The crumb's RowMap field is the drill's shape (SyntheticRowMapField), rebuilt from it.
                    containerBc.ContainerField = SyntheticRowMapField(dtResult, containerBc.Address);
                    containerBc.Label = DataTableViewLabel(dtResult);
                    var dtStatus = ContainerTruncation.FixedCapStatusLine(dtResult.Rows.Count, dtResult.RowCount, "rows");
                    if (dtStatus.Length > 0) StatusText = dtStatus;
                    PopulateDataTableRowFields(dtResult);
                    return;
                }

                // Re-walk the parent instance to get fresh container data
                string? parentClassAddr = null;
                if (Breadcrumbs.Count >= 2)
                {
                    var parentBc = Breadcrumbs[^2];
                    if (!string.IsNullOrEmpty(parentBc.ClassAddr))
                        parentClassAddr = parentBc.ClassAddr;
                }

                var parentResult = await _dump.WalkInstanceAsync(containerBc.Address, parentClassAddr, arrayLimit: ArrayLimit, previewLimit: PreviewLimit, fillGaps: FillGaps, ct: ct);
                if (Superseded()) return;
                await ApplyOwnerReadingAsync(containerBc, parentResult, keepFieldName, keepFieldOffset, Superseded, ct);
                return;
            }

            // If refreshing GWorld view (first breadcrumb only), re-fetch the world.
            // Must check Breadcrumbs.Count == 1 because a sub-World (e.g. S01L04) can share
            // the same address as GWorld — without this guard, auto-refresh at deeper levels
            // would incorrectly show the GWorld actor list instead of instance fields.
            if (_cachedWorld != null && CurrentAddress == _cachedWorld.WorldAddr
                && Breadcrumbs.Count == 1)
            {
                var world = await _dump.WalkWorldAsync(Constants.WorldWalkMaxDepth, ct: ct);
                if (Superseded()) return;
                _cachedWorld = world;
                PopulateFromWorld(world);
                RestoreSelectedField(keepFieldName, keepFieldOffset);
                return;
            }

            // Pass ClassAddr from current breadcrumb (needed for StructProperty context;
            // without it the DLL interprets struct memory as UObject → garbage → empty grid)
            string? classAddr = null;
            if (Breadcrumbs.Count > 0)
            {
                var current = Breadcrumbs[^1];
                if (!string.IsNullOrEmpty(current.ClassAddr))
                    classAddr = current.ClassAddr;
            }

            var result = await _dump.WalkInstanceAsync(CurrentAddress, classAddr, arrayLimit: ArrayLimit, previewLimit: PreviewLimit, fillGaps: FillGaps, ct: ct);
            result = await AutoFillGapsRetryAsync(result, CurrentAddress, classAddr);
            if (Superseded()) return;
            // Refresh re-walks the SAME object — keep the active field-search filter.
            // Refresh re-walks the object ON SCREEN (CurrentAddress), not the crumb. After a Back or
            // Parent whose walk failed those differ, and re-stamping would record the old level's
            // rows as the new crumb's — so a refresh keeps the stamp it found.
            UpdateDisplay(result, clearFieldSearch: false, restampRenderedCrumb: false);
            RestoreSelectedField(keepFieldName, keepFieldOffset);
        }
        // Before the timeout's catch: what became of an older refresh is no news once a newer one runs.
        catch (Exception) when (refresh != _refreshSeq) { }
        catch (OperationCanceledException) when (timeoutCts.IsCancellationRequested)
        {
            SetError(new TimeoutException(
                $"Refresh timed out after {Constants.LiveWalkerRefreshTimeoutMs / 1000}s — " +
                "the target object may have been destroyed in-game."));
        }
        catch (Exception ex)
        {
            SetError(ex);
        }
        finally
        {
            if (refresh == _refreshSeq) IsLoading = false;   // a newer refresh is still loading
        }
    }

    /// <summary>
    /// After a refresh rebuilds the field grid, re-select the row that was
    /// selected before (matched by name, preferring the same byte offset) and
    /// scroll it back into view — so Refresh / auto-refresh doesn't reset to the
    /// top. No-op when nothing was selected or the field is gone.
    /// </summary>
    private void RestoreSelectedField(string? name, int offset)
    {
        // ⚠ CLEAR, don't just return. Refresh replaces the rows in place
        // (`Fields[i] = newFields[i]`), which the DataGridCollectionView splits into a
        // Remove+Add per row; each one nudges CURRENCY, and the TwoWay SelectedItem
        // binding writes whatever row currency landed on back into SelectedField. So by
        // the time we get here the grid may already have invented a selection the user
        // never made: without the clear, a search followed by Refresh selects an unrelated
        // row that is merely near the bottom of the realized range. `[LWREFRESH-2026-08-21]`
        //
        // The name is the selection captured before the rows were rebuilt, so an empty
        // name means "nothing was selected before" — and the honest restore of "nothing"
        // is null, not "leave the phantom".
        if (string.IsNullOrEmpty(name)) { SelectedField = null; return; }

        LiveFieldValue? exact = null, byName = null;
        foreach (var f in Fields)
        {
            if (f.Name != name) continue;
            byName ??= f;
            if (f.Offset == offset) { exact = f; break; }
        }

        var hit = exact ?? byName;
        // Same reasoning when the previously-selected field is GONE from the new walk:
        // we cannot restore what the user had, and a grid-invented row is worse than an
        // empty selection because the next action (copy address, drill, freeze) would
        // silently act on it.
        if (hit == null) { SelectedField = null; return; }

        SelectedField = hit;
        ScrollToFieldRequested?.Invoke(hit.Name);
    }

    /// <summary>[LW-CONTAINER-VIEW-CLASSNAME-ACTIONS] The refusal line the last refused Addr put up, until an Addr
    /// copies.</summary>
    private string? _addrRefusal;

    [RelayCommand]
    private async Task CopyFieldAddressAsync(LiveFieldValue? field)
    {
        if (field == null) return;
        if (RefuseOnDefinitionView(AddrLabel))
        {
            _addrRefusal = StatusText;
            return;
        }

        try
        {
            // The row's own resolved address: the value the Address column shows and Edit uses (Hex / +CE take the
            // payload address derived from it). A row without one is refused, never worked out as the object shown +
            // the row's Offset. A walk at a readable address stamps every instance row it renders (UpdateDisplay), and
            // a table's RowMap row carries its own (SyntheticRowMapField), so that sum would only be reached where it is
            // wrong: a container row's offset counts from the container's buffer (a DataTable row whose pointer reads null
            // has no other), an actor row on the GWorld view has no slot in the world, and rows a re-root or Back
            // has left belong to another object than the one now shown. [LW-CONTAINER-VIEW-CLASSNAME-ACTIONS]
            if (HasNoRowAddress(field))
            {
                StatusText = _addrRefusal = NoRowAddressText(AddrLabel);
                _log.Info($"{AddrLabel} refused: {field.Name} has no address of its own (offset 0x{field.Offset:X})");
                return;
            }
            var hexAddr = field.FieldAddress;

            var formatted = AddressHelper.FormatAddress(
                hexAddr, _engineState?.CeModuleName, _engineState?.ModuleBase, AddrFormat);
            await _platform.CopyToClipboardAsync(formatted);
            // A copy writes no line of its own, so a refusal an earlier Addr put up would say this one did nothing.
            // Only that line goes, matched by its text: a line put up since stays unless it has the same words.
            if (_addrRefusal is { } refusal && StatusText == refusal) StatusText = "";
            _addrRefusal = null;
        }
        catch (Exception ex)
        {
            _log.Error($"Failed to copy address for {field.Name}", ex);
        }
    }

    [RelayCommand]
    private async Task CopyFieldNameAsync(LiveFieldValue? field)
    {
        if (field == null || string.IsNullOrEmpty(field.Name)) return;

        try
        {
            await _platform.CopyToClipboardAsync(field.Name);
        }
        catch (Exception ex)
        {
            _log.Error($"Failed to copy name for {field.Name}", ex);
        }
    }

    /// <summary>Open the Instance Finder for this field's pointed-to object class.
    /// Only meaningful for object-pointer fields — PtrClassName holds the runtime
    /// class of the referenced object (empty for scalars / null pointers), which
    /// also gates the button's visibility. MainWindow switches to the Instance
    /// Finder tab and runs the search.</summary>
    [RelayCommand]
    private void OpenFieldInInstanceFinder(LiveFieldValue? field)
    {
        if (field == null || string.IsNullOrEmpty(field.PtrClassName)) return;
        NavigateToInstanceFinder?.Invoke(field.PtrClassName);
    }

    [RelayCommand]
    private async Task CopyPtrAddressAsync(LiveFieldValue? field)
    {
        if (field == null || string.IsNullOrEmpty(field.PtrAddress)) return;

        try
        {
            var formatted = AddressHelper.FormatAddress(
                field.PtrAddress, _engineState?.CeModuleName, _engineState?.ModuleBase, AddrFormat);
            await _platform.CopyToClipboardAsync(formatted);
        }
        catch (Exception ex)
        {
            _log.Error($"Failed to copy ptr address for {field.Name}", ex);
        }
    }

    // --- AOBMaker CE Plugin: hex view navigation ---

    /// <summary>Check AOBMaker availability (called after data load).</summary>
    public async Task CheckAobMakerAsync()
    {
        if (_aobMaker == null) return;
        _lastAobMakerCheck = Environment.TickCount64;
        bool ok;
        try
        {
            ok = await _aobMaker.CheckAvailabilityAsync();
        }
        catch { ok = false; }
        ApplyAobMakerProbe(ok);   // [R7-S12]
    }

    /// <summary>
    /// Fire-and-forget AOBMaker availability check with cooldown.
    /// Detects both CE starting (buttons enable) and CE closing (buttons disable).
    /// Skips if last check was within <see cref="AobMakerCheckCooldown"/> to avoid
    /// spamming pipe connects on rapid navigation (2s timeout when CE not running).
    /// Public so MainWindow's tab-switch handler can also re-check on tab activation.
    /// </summary>
    public void TryCheckAobMaker()
    {
        if (_aobMaker == null) return;
        if (_lastAobMakerCheck is long t
            && Environment.TickCount64 - t < (long)AobMakerCheckCooldown.TotalMilliseconds) return;
        _ = CheckAobMakerAsync();
    }

    /// <summary>Strip leading "0x" prefix for AOBMaker hex navigation.</summary>
    private static string StripHexPrefix(string addr)
        => addr.StartsWith("0x", StringComparison.OrdinalIgnoreCase) ? addr[2..] : addr;

    // --- Live Edit Mode ---

    /// <summary>Whether a field value is currently being edited. Suppresses auto-refresh.</summary>
    public bool IsEditing
    {
        get => _isEditing;
        set { _isEditing = value; OnPropertyChanged(); }
    }

    /// <summary>
    /// Commit an inline field edit: validate, convert to bytes, write to game memory.
    /// </summary>
    public async Task CommitFieldEditAsync(LiveFieldValue field, string newValue)
    {
        if (field == null || string.IsNullOrEmpty(field.FieldAddress)) return;

        try
        {
            ClearStatus();
            string? readBackMismatch = null;

            // BoolProperty [A3-BOOL-NATIVE-NOWRITE]: a NATIVE bool (every Blueprint bool, a plain
            // `bool bFoo;`, a container element) arrives with mask 0, and ApplyBoolMask(cur, 0, v)
            // returns `cur` — so writing through it would write back the byte just read and print "Written".
            // Native -> 0x01 / 0x00; a single-bit mask -> read-modify-write; anything else is an
            // unresolved probe and is REFUSED (a whole-byte write there flips up to 7 siblings).
            if (field.TypeName == "BoolProperty")
            {
                if (!FieldValueConverter.TryParseBool(newValue, out var boolVal))
                {
                    StatusText = $"Invalid bool value: {newValue} (expected true/false/1/0)";
                    return;
                }

                var mode = FieldValueConverter.PlanBoolWrite(field.BoolNative, field.BoolFieldMask);
                if (mode == FieldValueConverter.BoolWriteMode.Refuse)
                {
                    StatusText = $"Not written: {field.Name}'s bit could not be resolved on this engine — "
                               + "its byte may hold up to 8 packed bools, and writing it whole could flip its neighbours.";
                    _log.Warn($"EDIT refused {field.Name} @ {field.FieldAddress}: bool neither native nor single-bit (mask 0x{field.BoolFieldMask:X2})");
                    return;
                }

                // Write address = field address + boolByteOffset
                var baseAddr = Convert.ToUInt64(
                    field.FieldAddress.Replace("0x", "").Replace("0X", ""), 16);
                var writeAddr = $"0x{baseAddr + (ulong)field.BoolByteOffset:X}";

                byte toWrite;
                if (mode == FieldValueConverter.BoolWriteMode.NativeByte)
                {
                    toWrite = boolVal ? (byte)1 : (byte)0;
                }
                else
                {
                    var currentBytes = await _dump.ReadMemAsync(writeAddr, 1);
                    toWrite = FieldValueConverter.ApplyBoolMask(currentBytes[0], field.BoolFieldMask, boolVal);
                }
                await _dump.WriteMemAsync(writeAddr, new[] { toWrite });

                // Read it back: "Written" is a claim about the game, not about the call. A field
                // the game recomputes every tick (or a wrong address) reads back unchanged.
                var back = (await _dump.ReadMemAsync(writeAddr, 1))[0];
                bool nowReads = mode == FieldValueConverter.BoolWriteMode.NativeByte
                    ? back != 0
                    : (back & field.BoolFieldMask) != 0;
                if (nowReads != boolVal)
                {
                    readBackMismatch = $"⚠ Wrote {field.Name} = {newValue}, but the game now reads "
                                     + $"{(nowReads ? "true" : "false")} (byte 0x{back:X2}) — it may be recomputing this field.";
                    _log.Warn($"EDIT {field.Name} @ {writeAddr}: wrote 0x{toWrite:X2}, read back 0x{back:X2}");
                }
            }
            else
            {
                // Standard scalar / enum conversion
                var (success, data, error) = FieldValueConverter.TryConvert(
                    field.TypeName, newValue, field.Size, field.EnumEntries);

                if (!success)
                {
                    StatusText = $"Invalid value for {field.Name}: {error}";
                    return;
                }

                await _dump.WriteMemAsync(field.FieldAddress, data);
            }

            // Refresh to show updated value, then restore selection to the edited row
            var editedName = field.Name;
            var editedOffset = field.Offset;
            await RefreshAsync();

            var restored = Fields?.FirstOrDefault(f => f.Name == editedName && f.Offset == editedOffset);
            if (restored != null)
                SelectedField = restored;

            StatusText = readBackMismatch ?? $"Written: {field.Name} = {newValue}";
            _log.Info($"EDIT {field.Name} ({field.TypeName}) @ {field.FieldAddress} = {newValue}");
        }
        catch (Exception ex)
        {
            StatusText = $"Write failed for {field.Name}: {ex.Message}";
            _log.Error($"Failed to write {field.Name} @ {field.FieldAddress}", ex);
        }
    }

    [RelayCommand]
    private async Task HexFieldAddressAsync(LiveFieldValue? field)
    {
        if (field != null && RefuseOnDefinitionView(HexLabel)) return;
        if (_aobMaker == null || field == null) return;
        if (HasNoRowAddress(field)) { StatusText = NoRowAddressText(HexLabel); return; }
        // PayloadAddress, not FieldAddress: on a checked build a delegate's bytes start
        // 8 bytes after the field, and parking CE's hex view on the access detector shows
        // a qword that reads 0. See LiveFieldValue.PayloadAddress.
        await HexAsync(field.PayloadAddress, field.Name);
    }

    /// <summary>[AOBM-LIVEWALKER-HEX-SILENT] Move CE's hex view and say so, or say why not: CE refusing and the plugin
    /// being gone read the same from a dropped result, and only the status line can tell the user which.</summary>
    private async Task HexAsync(string address, string label)
    {
        var (text, _) = await AobMakerActions.MoveViewAsync(_aobMaker!, address, label, _log, disassembler: false);
        StatusText = text;
        ApplyAobMakerProbe(_aobMaker!.IsAvailable);
    }

    internal const string KeyPtrTargetLabel = "str.LiveWalker.PtrTargetLabel";
    internal const string KeyNoHeader = "str.LiveWalker.NoHeader";
    private static string NoHeaderText => AobMakerStatus.Say(KeyNoHeader,
        "⚠ No UObject header at this address — freed, or not an object. Re-open it from \U0001F30D GWorld or the finder.");
    internal const string KeyUnreadable = "str.LiveWalker.Unreadable";
    private static string UnreadableText => AobMakerStatus.Say(KeyUnreadable,
        "⚠ This object is no longer readable (freed?) — re-open it from \U0001F30D GWorld or the finder.");
    internal const string KeyStale = "str.LiveWalker.Stale";
    private static string StaleText => AobMakerStatus.Say(KeyStale,
        "⚠ This object appears to have been freed/recycled — re-open it from \U0001F30D GWorld or the finder.");
    /// <summary>[LEAD-LW-BACK-CACHED-ELEMENTS] A container view whose owner, read again, no longer has the container
    /// field.</summary>
    internal const string KeyContainerFieldGone = "str.LiveWalker.ContainerFieldGone";
    internal static string ContainerFieldGoneText(string field, string owner) => AobMakerStatus.Say(KeyContainerFieldGone,
        "⚠ {0} is no longer on {1}, so its element rows were dropped — re-open it from \U0001F30D GWorld or the finder.",
        field, owner);
    /// <summary>[LEAD-BOOKMARK-SAMECLASS-RECYCLE] A container view whose owner's address, read again, holds another
    /// object.</summary>
    internal const string KeyContainerOwnerReplaced = "str.LiveWalker.ContainerOwnerReplaced";
    internal static string ContainerOwnerReplacedText(string now, string was, string field) => AobMakerStatus.Say(
        KeyContainerOwnerReplaced,
        "⚠ {0} now sits where {1} was, so {2}'s element rows were dropped — re-open it from \U0001F30D GWorld or the finder.",
        now, was, field);
    internal const string KeyDefinitionView = "str.LiveWalker.DefinitionView";
    internal static string DefinitionViewText => AobMakerStatus.Say(KeyDefinitionView,
        "ℹ This is a type definition (its member layout), not a live object: its rows have no address and no value, "
        + "so they cannot be edited, frozen or exported as data.");
    internal const string KeyDefinitionNoData = "str.Walk.DefinitionNoData";
    /// <summary>[CEXML-DEFINITION-VIEW-AS-DATA] An action that reads or writes a row's memory, refused on a definition
    /// view: the offsets describe instances of the type, and at the type object's address they land on its own fields.
    /// Instance Finder says the same.</summary>
    internal static string DefinitionNoDataText(string action) => AobMakerStatus.Say(KeyDefinitionNoData,
        "⚠ {0}: nothing done — this is a type definition (its member layout), not a live object, so there is no data "
        + "at these offsets.", action);
    // The refused actions are named by their buttons' own labels.
    internal const string KeyExportCeLabel = "str.LiveWalker.ExportCE";
    internal static string ExportCeLabel => AobMakerStatus.Say(KeyExportCeLabel, "Copy CE XML");
    internal const string KeyAddrLabel = "str.LiveWalker.Addr";
    internal static string AddrLabel => AobMakerStatus.Say(KeyAddrLabel, "Addr");
    internal const string KeyHexLabel = "str.Pointers.AobMakerHex";
    internal static string HexLabel => AobMakerStatus.Say(KeyHexLabel, "HEX");
    internal const string KeyAddToCeLabel = "str.LiveWalker.AddToCe";
    internal static string AddToCeLabel => AobMakerStatus.Say(KeyAddToCeLabel, "+CE");
    internal const string KeyPushCeFieldLabel = "str.LiveWalker.PushCeField";
    internal static string PushCeFieldLabel => AobMakerStatus.Say(KeyPushCeFieldLabel, "+CE Field (flat)");
    internal const string KeyFuncGenScriptLabel = "str.LiveWalker.FuncGenScript";
    internal static string FuncGenScriptLabel => AobMakerStatus.Say(KeyFuncGenScriptLabel, "INV");
    internal const string KeyFuncPipeInvokeLabel = "str.LiveWalker.FuncPipeInvoke";
    internal static string FuncPipeInvokeLabel => AobMakerStatus.Say(KeyFuncPipeInvokeLabel, "PIPE");
    internal const string KeyFuncCopyBakedLabel = "str.LiveWalker.FuncCopyBaked";
    internal static string FuncCopyBakedLabel => AobMakerStatus.Say(KeyFuncCopyBakedLabel, "AA(Baked)");
    internal const string KeyFuncAsmLabel = "str.Pointers.AobMakerAsm";
    internal static string FuncAsmLabel => AobMakerStatus.Say(KeyFuncAsmLabel, "ASM");

    /// <summary>[LEAD-LW-NULLROW-HEX] A row with no address of its own: none was read, or the one read is 0 (a
    /// DataTable row whose row pointer reads null arrives as "0x0"). Every row action that reads or marks the row's
    /// memory refuses it, rather than send CE to address 0.</summary>
    private static bool HasNoRowAddress(LiveFieldValue field) => ParseHexAddr(field.FieldAddress) == 0;

    // [LEAD-DT-EXPORT-64ROWS] [CEXPORT-NESTED-TRUNC-NOTE] The export limit warning's words. An entry is held open
    // -- "Name (Kind: ..." -- and closed by the nested words or by ")".
    internal const string KeyTablePageCut = "str.LiveWalker.TablePageCut";
    internal static string TablePageCutText(string entries) => AobMakerStatus.Say(KeyTablePageCut,
        "⚠ Only the first page of a table's rows is read: {0}", entries);
    internal const string KeyTableCutEntry = "str.LiveWalker.TableCutEntry";
    internal static string TableCutEntryText(string name, int rows, int exported) => AobMakerStatus.Say(
        KeyTableCutEntry, "{0} (DataTable: {1:N0} rows, {2:N0} exported", name, rows, exported);
    internal const string KeyNestedOnce = "str.LiveWalker.NestedOnce";
    internal static string NestedOnceText(string entry) => AobMakerStatus.Say(KeyNestedOnce, "{0}, nested)", entry);
    internal const string KeyNestedMany = "str.LiveWalker.NestedMany";
    internal static string NestedManyText(string entry, int objects) => AobMakerStatus.Say(KeyNestedMany,
        "{0}, nested, in {1} objects)", entry, objects);
    internal const string KeyNestedMore = "str.LiveWalker.NestedMore";
    internal static string NestedMoreText(int more) => AobMakerStatus.Say(KeyNestedMore, "and {0} more nested", more);

    internal const string KeyDataTableNotRestored = "str.LiveWalker.DataTableNotRestored";
    internal static string DataTableNotRestoredText => AobMakerStatus.Say(KeyDataTableNotRestored,
        "⚠ This DataTable view did not restore: the DataTable at its saved address is gone or has changed. The grid "
        + "shows what is at that address now.");

    internal const string KeyNoRowAddress = "str.LiveWalker.NoRowAddress";
    /// <summary>[LW-CONTAINER-VIEW-CLASSNAME-ACTIONS] A row action refused: the row has no address of its own, and none
    /// is worked out from its offset.</summary>
    internal static string NoRowAddressText(string action) => AobMakerStatus.Say(KeyNoRowAddress,
        "⚠ {0}: nothing done — no address was read for this row, and none is worked out from its offset.", action);

    internal const string KeyFunctionsLoading = "str.LiveWalker.FunctionsLoading";
    /// <summary>[LW-BACK-CONTAINER-HEADER-ADDR] A Functions row action refused while the rows are the previous
    /// class's.</summary>
    internal static string FunctionsLoadingText(string action) => AobMakerStatus.Say(KeyFunctionsLoading,
        "⚠ {0}: nothing done — this object's functions are still loading, and the rows shown are the previous "
        + "object's.", action);

    /// <summary>The status line for a walk that found no object to read, or null when it read one. One copy, because a
    /// Refresh inside a container view walks the PARENT, and must say what a walk of that object says.
    /// [WALK-NULLCLASS-SILENT]</summary>
    internal static string? GoneObjectStatus(InstanceWalkResult result)
        => result.IsUnreadable ? UnreadableText
         : result.IsNoHeader ? NoHeaderText
         : result.IsStale ? StaleText
         : null;

    /// <summary>The same verdict, named for a log line; null when the walk read an object.</summary>
    private static string? GoneVerdict(InstanceWalkResult result)
        => result.IsUnreadable ? "unreadable"
         : result.IsNoHeader ? "no UObject header"
         : result.IsStale ? "stale/recycled"
         : null;

    /// <summary>A pointer field's HEX lands on what it points at; the field's name alone would read as the field.</summary>
    internal static string PtrTargetLabel(string field) => AobMakerStatus.Say(KeyPtrTargetLabel, "{0} target", field);

    [RelayCommand]
    private async Task HexPtrAddressAsync(LiveFieldValue? field)
    {
        if (_aobMaker == null || field == null || string.IsNullOrEmpty(field.PtrAddress)) return;
        await HexAsync(field.PtrAddress, PtrTargetLabel(field.Name));
    }

    [RelayCommand]
    private async Task HexObjectAddressAsync()
    {
        if (_aobMaker == null || string.IsNullOrEmpty(CurrentAddress)) return;
        await HexAsync(CurrentAddress, CurrentObjectName);
    }

    /// <summary>This UFunction's Blueprint bytecode as text.</summary>
    [RelayCommand]
    private async Task ShowFuncScriptAsync(FunctionInfoModel? func)
    {
        if (func == null || RefusedWhileFunctionsLoad(Res.Get("str.Script.Open"))) return;
        await Views.FunctionScriptDialog.ShowForFunctionAsync(func.Name, func.Address, _dump, _platform);
    }

    /// <summary>[AOBM-FUNC-DISASM] This UFunction's native code in CE's disassembler, plus a record to right-click.</summary>
    [RelayCommand]
    private async Task AsmFunctionAsync(FunctionInfoModel? func)
    {
        if (func == null || RefusedWhileFunctionsLoad(FuncAsmLabel)) return;
        if (_aobMaker == null || string.IsNullOrEmpty(func.Address)) return;
        StatusText = await AobMakerActions.DisassembleFunctionAsync(_aobMaker, _dump, func.Address, func.Name, _log);
        ApplyAobMakerProbe(_aobMaker.IsAvailable);
    }

    // --- AOBMaker CE Plugin: one-click "Add to CE" memory record ---

    /// <summary>
    /// Add a single typed CE memory record at this field's own address (instance base +
    /// offset), labelled with the field name and typed to match the field. One-click
    /// alternative to copy-address-then-build-the-record-by-hand, so the user can jump
    /// straight to CE's "Find out what accesses this address". Its multi-select batch form is
    /// <see cref="PushCeFieldToCeAsync"/> (+CE Field (flat)), which sends the same PayloadAddress;
    /// Copy CE Field is the hierarchical clipboard form. [A4-PUSHCE-UNPADDED]
    /// </summary>
    [RelayCommand]
    private async Task AddFieldToCeAsync(LiveFieldValue? field)
    {
        if (field != null && RefuseOnDefinitionView(AddToCeLabel)) return;
        if (_aobMaker == null || field == null) return;
        if (HasNoRowAddress(field)) { StatusText = NoRowAddressText(AddToCeLabel); return; }
        var t = CeXmlExportService.MapFieldToCeRecordType(field, DropDownLimit);
        // PayloadAddress for the same reason the CE XML exporter adds the pad: a record left
        // on the access detector points at a qword that reads 0 on every checked build.
        await AddRecordToCeAsync(field.Name, field.PayloadAddress, t, "field");
    }

    /// <summary>
    /// Add a single CE memory record at this field's pointer target (the dereferenced
    /// object/struct base), typed as an 8-byte hex pointer. Only meaningful for navigable
    /// pointer fields (PtrAddress populated).
    /// </summary>
    [RelayCommand]
    private async Task AddPtrToCeAsync(LiveFieldValue? field)
    {
        if (_aobMaker == null || field == null || string.IsNullOrEmpty(field.PtrAddress)) return;
        await AddRecordToCeAsync(field.Name, field.PtrAddress, CeXmlExportService.PointerRecordType, "ptr");
    }

    /// <summary>
    /// Shared back-end for the per-row Add-to-CE buttons: push one typed memory record to
    /// CE via the AOBMaker plugin and reflect the outcome in the status line. Keeps the
    /// always-visible toolbar chip honest by syncing <see cref="IsAobMakerAvailable"/> to
    /// the bridge's post-call state.
    /// </summary>
    private async Task AddRecordToCeAsync(string name, string address,
        CeXmlExportService.CeRecordType t, string kind)
    {
        try
        {
            // [AOBM-PLUSCE-FIDELITY] The shared push: a bit-field bool or an FString goes through the record tree.
            var push = await AobMakerActions.PushRecordAsync(_aobMaker!,
                Services.PackedLayoutNotice.RecordNamePrefix + name, address, t, CeStringLength, _log);
            var ok = push.Added;
            ApplyAobMakerProbe(_aobMaker!.IsAvailable);
            StatusText = ok
                ? $"Added to CE: {name}" + AobMakerActions.DegradedSuffix(push)
                : (_aobMaker.IsAvailable
                    ? $"CE rejected record for {name}"
                    : AobMakerUnavailable.Text(_aobMaker));   // [W1-PIPEBUSY-STATUS]
        }
        catch (Exception ex)
        {
            _log.Error($"AOBMaker Add-to-CE ({kind}) failed for {name}", ex);
            StatusText = $"Add to CE failed: {ex.Message}";
        }
    }

    [RelayCommand]
    private async Task CopyCurrentAddressAsync()
    {
        if (string.IsNullOrEmpty(CurrentAddress)) return;

        try
        {
            var formatted = AddressHelper.FormatAddress(
                CurrentAddress, _engineState?.CeModuleName, _engineState?.ModuleBase, AddrFormat);
            await _platform.CopyToClipboardAsync(formatted);
        }
        catch (Exception ex)
        {
            _log.Error($"Failed to copy current address", ex);
        }
    }

    [RelayCommand]
    private async Task CopyCurrentNameAsync()
    {
        if (string.IsNullOrEmpty(CurrentObjectName)) return;

        try
        {
            await _platform.CopyToClipboardAsync(CurrentObjectName);
        }
        catch (Exception ex)
        {
            _log.Error($"Failed to copy current name", ex);
        }
    }

    [RelayCommand]
    private async Task CopyCurrentClassNameAsync()
    {
        if (string.IsNullOrEmpty(CurrentClassName)) return;

        try
        {
            await _platform.CopyToClipboardAsync(CurrentClassName);
        }
        catch (Exception ex)
        {
            _log.Error($"Failed to copy current class name", ex);
        }
    }

    [RelayCommand]
    private async Task CopyOuterAddressAsync()
    {
        if (string.IsNullOrEmpty(CurrentOuterAddr) || CurrentOuterAddr == "0x0") return;

        try
        {
            var formatted = AddressHelper.FormatAddress(
                CurrentOuterAddr, _engineState?.CeModuleName, _engineState?.ModuleBase, AddrFormat);
            await _platform.CopyToClipboardAsync(formatted);
        }
        catch (Exception ex)
        {
            _log.Error($"Failed to copy outer address", ex);
        }
    }

    [RelayCommand]
    private async Task CopyOuterNameAsync()
    {
        if (string.IsNullOrEmpty(CurrentOuterName)) return;

        try
        {
            await _platform.CopyToClipboardAsync(CurrentOuterName);
        }
        catch (Exception ex)
        {
            _log.Error($"Failed to copy outer name", ex);
        }
    }

    [RelayCommand]
    private async Task CopyOuterClassNameAsync()
    {
        if (string.IsNullOrEmpty(CurrentOuterClassName)) return;

        try
        {
            await _platform.CopyToClipboardAsync(CurrentOuterClassName);
        }
        catch (Exception ex)
        {
            _log.Error($"Failed to copy outer class name", ex);
        }
    }

    /// <summary>Navigate CE's hex view to the Outer object's address (AOBMaker plugin).
    /// Mirrors <see cref="HexObjectAddressAsync"/> but targets the Outer (parent) base.</summary>
    [RelayCommand]
    private async Task HexOuterAddressAsync()
    {
        if (_aobMaker == null || string.IsNullOrEmpty(CurrentOuterAddr) || CurrentOuterAddr == "0x0") return;
        await HexAsync(CurrentOuterAddr, CurrentOuterName);
    }

    // ========================================
    // Auto-refresh
    // ========================================

    /// <summary>
    /// Reacts to IsAutoRefreshing changes (driven by ToggleButton.IsChecked binding).
    /// Starts or stops the auto-refresh timer accordingly.
    /// </summary>
    partial void OnIsAutoRefreshingChanged(bool value)
    {
        if (value)
            StartAutoRefreshTimer();
        else
            StopAutoRefreshTimer();
    }

    partial void OnAutoRefreshIntervalSecChanged(int value)
    {
        OnPropertyChanged(nameof(AutoRefreshIntervalSecValue));
        // Enforce minimum interval (dynamic minimum from benchmark)
        if (value < AutoRefreshMinSec)
        {
            AutoRefreshIntervalSec = AutoRefreshMinSec;
            return;
        }

        // Update timer interval if already running
        if (_autoRefreshTimer != null && _autoRefreshTimer.IsEnabled)
        {
            _autoRefreshTimer.Interval = TimeSpan.FromSeconds(value);
            _countdownRemaining = value; // Reset countdown to new interval
        }
    }

    private void StartAutoRefreshTimer()
    {
        // Stop existing timer, but don't reset IsAutoRefreshing
        if (_autoRefreshTimer != null)
        {
            _autoRefreshTimer.Stop();
            _autoRefreshTimer.Tick -= OnAutoRefreshTick;
            _autoRefreshTimer = null;
        }

        // Reset benchmark state — first tick will measure refresh duration
        _isAutoRefreshBenchmarked = false;

        var interval = Math.Max(AutoRefreshIntervalSec, AutoRefreshMinSec);
        _autoRefreshTimer = new DispatcherTimer
        {
            Interval = TimeSpan.FromSeconds(interval)
        };
        _autoRefreshTimer.Tick += OnAutoRefreshTick;
        _autoRefreshTimer.Start();

        // Start 1-second countdown timer for status display
        StopCountdownTimer();
        _autoRefreshResumePending = false;   // we ARE running now; nothing left to resume
        _countdownRemaining = interval;
        AutoRefreshStatusText = AutoRefreshCadence.LabelFor(_countdownRemaining);
        _countdownTimer = new DispatcherTimer { Interval = TimeSpan.FromSeconds(1) };
        _countdownTimer.Tick += OnCountdownTick;
        _countdownTimer.Start();
    }

    private void StopCountdownTimer()
    {
        if (_countdownTimer != null)
        {
            _countdownTimer.Stop();
            _countdownTimer.Tick -= OnCountdownTick;
            _countdownTimer = null;
        }
    }

    /// <summary>
    /// One second of the status countdown. Delegates the rule to
    /// <see cref="AutoRefreshCadence.Step"/>, which re-arms at zero, so a permanently
    /// skipped tick cannot pin the label at "0s" forever with the Auto toggle still
    /// reading ON (<c>[AUTOREFRESH-2026-08-19]</c>).
    /// </summary>
    private void OnCountdownTick(object? sender, EventArgs e)
    {
        var step = AutoRefreshCadence.Step(
            _countdownRemaining,
            AutoRefreshCadence.NormalizeInterval(AutoRefreshIntervalSec, AutoRefreshMinSec),
            CurrentSkipReason());

        _countdownRemaining = step.Remaining;
        AutoRefreshStatusText = step.Label;
    }

    /// <summary>Why the next auto-refresh tick would (or would not) do any work.</summary>
    private AutoRefreshSkip CurrentSkipReason()
        => AutoRefreshCadence.Classify(_isAutoRefreshing_InProgress, _isEditing, HasData, CurrentAddress);

    public void StopAutoRefreshTimer() => StopAutoRefreshTimer(resumable: false);

    /// <param name="resumable">
    /// True when something OUTSIDE the user's control stopped auto-refresh — the pipe
    /// dropping, or switching away from the Live Walker tab. The panel then re-arms
    /// itself (<see cref="ResumeAutoRefreshIfPending"/>) once it is rooted on data
    /// again, so a reconnect or a trip to another tab does not silently leave Auto off.
    /// False for a user untick and for every navigation re-root: those must stay off
    /// until the user ticks Auto again.
    /// </param>
    public void StopAutoRefreshTimer(bool resumable)
    {
        // Capture before the teardown clears both witnesses.
        bool wasRunning = _autoRefreshTimer != null || IsAutoRefreshing;

        if (_autoRefreshTimer != null)
        {
            _autoRefreshTimer.Stop();
            _autoRefreshTimer.Tick -= OnAutoRefreshTick;
            _autoRefreshTimer = null;
        }

        StopCountdownTimer();
        IsAutoRefreshing = false;

        // Reset dynamic minimum and benchmark state on stop (tab switch, navigation, etc.)
        AutoRefreshMinSec = Constants.MinAutoRefreshIntervalSec;
        _isAutoRefreshBenchmarked = false;
        AutoRefreshStatusText = AutoRefreshCadence.LabelIdle;

        // MUST be last: the `IsAutoRefreshing = false` above re-enters this method
        // through OnIsAutoRefreshingChanged with resumable:false, which would clear
        // the flag again if it were set any earlier.
        //
        // Only a stop of a RUNNING timer may write the flag. A stop that had nothing to
        // stop leaves it alone — otherwise the ordinary reconnect path would
        // eat it: disconnect arms the resume, then the first navigation after the
        // reconnect (StartFromWorld / NavigateToAddress / Locate / bookmark) calls the
        // plain non-resumable overload and would clear it a moment before UpdateDisplay
        // got the chance to act on it.
        if (wasRunning)
            _autoRefreshResumePending = resumable;
    }

    /// <summary>
    /// Re-arm auto-refresh after the reason it was suspended has gone away — a
    /// reconnect that re-roots the panel, or coming back to the Live Walker tab.
    /// No-op unless something out of the user's control stopped it AND there is now
    /// an object to refresh; see <see cref="AutoRefreshCadence.ShouldResume"/>.
    /// </summary>
    public void ResumeAutoRefreshIfPending()
    {
        if (!AutoRefreshCadence.ShouldResume(_autoRefreshResumePending, IsAutoRefreshing,
                                             HasData, CurrentAddress))
            return;

        _autoRefreshResumePending = false;
        IsAutoRefreshing = true;   // -> OnIsAutoRefreshingChanged -> StartAutoRefreshTimer
    }

    /// <summary>Drop the live walk state so a reconnect never shows an object (and
    /// its live addresses) from the previous game, and STOP the auto-refresh timer so
    /// it can't re-walk a dead pipe. Deliberately preserves the persisted
    /// per-game <see cref="BookmarkSlots"/> / <c>_activePeHash</c> / SearchHistory —
    /// those are reloaded on reconnect and must survive a disconnect.</summary>
    public void ClearOnDisconnect()
    {
        // resumable: the PIPE stopped auto-refresh, not the user. A disconnect stops the
        // timer (it would otherwise re-walk a dead pipe, and after a reconnect to a
        // DIFFERENT game it would walk the previous game's addresses) — but stopping it
        // with no way back would leave Auto silently off for the rest of the session. The panel
        // re-arms itself from OnHasDataChanged / OnCurrentAddressChanged once it is
        // rooted on data again — NOT from UpdateDisplay, which "Start from GWorld" and
        // the container views never reach.
        StopAutoRefreshTimer(resumable: true);   // also sets IsAutoRefreshing = false
        _exportCancelledByDisconnect = _exportCts;   // [LW-DISCONNECT-STALE-STATUS] nobody pressed Cancel
        _exportCts?.Cancel();

        // [A4-LW-DISCONNECT-PARENT] The whole displayed node, through the helper that owns it. HasParent and
        // CurrentOuter* left in place would let the Parent button walk the previous process's Outer after a reconnect.
        ClearDisplayedNode();
        // The References header and its flag, not only the rows.
        ClearReferences();
        ClearOwnedObjects();
        // [LW-DISCONNECT-STALE-STATUS] And the status and error lines. The panel shows each whenever it is non-empty,
        // so a Find Refs line would quote a scan of the dead process above the next game's landing view.
        ClearStatus();
        // And the FULL function list the Functions filter rebuilds from. Clearing only the visible list would let the
        // next filter edit bring the previous game's UFunctions back. (The filter box is not blanked, so there is
        // nothing for the keyword memory to Flush.)
        ClearFunctionList();
        // [LW-BACK-CONTAINER-HEADER-ADDR] No list, so no class on screen: a view with this class again must load it.
        _currentClassAddr = "";
        FunctionsClassName = "";
        _enumNamesFailed = false;   // [CEXPORT-ENUMNAMES-NOTE] the DLL's latch is the previous process's
        ClearForwardStack();
        _replacedSpine = null;
        _cachedWorld = null;
        _selectedFieldsSnapshot.Clear();
        SelectedFieldsCount = 0;

        SelectedField = null;
        CurrentAddress = "";
        CurrentObjectName = "";
        CurrentClassName = "";
        HasData = false;
        LocateFailureMessage = "";
    }

    /// <summary>
    /// Stop both DispatcherTimers when the VM is destroyed.
    /// Without this, a still-registered Tick handler keeps the VM rooted by
    /// the Avalonia dispatcher, so the timer fires post-disposal — at best
    /// wasting work, at worst crashing on stale state.
    /// </summary>
    public void Dispose()
    {
        if (_disposed) return;
        _disposed = true;

        // StopAutoRefreshTimer already handles both _autoRefreshTimer and
        // _countdownTimer (via StopCountdownTimer) — single call covers it.
        StopAutoRefreshTimer();

        if (_hookedFields != null)
        {
            _hookedFields.CollectionChanged -= OnFieldsRebuilt;
            _hookedFields = null;
        }

        _searchHistoryDebounce?.Dispose();
        _searchHistoryDebounce = null;

        _functionFilterMemory.Dispose();

        // Abort any in-flight export walk so a pending drilldown unwinds on teardown.
        _exportCts?.Cancel();
        _exportCts?.Dispose();
        _exportCts = null;

        GC.SuppressFinalize(this);
    }

    private async void OnAutoRefreshTick(object? sender, EventArgs e)
    {
        // Anti-flooding: skip if a refresh is already in progress or no data to refresh.
        // Uses a dedicated flag (_isAutoRefreshing_InProgress) to prevent re-entrant calls
        // from the DispatcherTimer firing while a previous refresh is still awaiting.
        if (CurrentSkipReason() != AutoRefreshSkip.None)
        {
            // A SKIPPED tick still has to re-arm the countdown, or a tick that kept
            // skipping would freeze the label at "0s" forever and report nothing at all
            // ([AUTOREFRESH-2026-08-19]). OnCountdownTick shows the reason.
            _countdownRemaining = AutoRefreshCadence.NormalizeInterval(AutoRefreshIntervalSec, AutoRefreshMinSec);
            return;
        }

        _isAutoRefreshing_InProgress = true;
        try
        {
            var sw = Stopwatch.StartNew();
            await RefreshAsync();
            sw.Stop();

            var durationSec = (int)Math.Ceiling(sw.Elapsed.TotalSeconds);

            // Benchmark: on first successful auto-refresh, check if the interval is too short.
            // If refresh took longer than the user's interval, auto-clamp the minimum.
            if (!_isAutoRefreshBenchmarked)
            {
                _isAutoRefreshBenchmarked = true;

                if (durationSec >= AutoRefreshIntervalSec)
                {
                    var newMin = durationSec + Constants.AutoRefreshBenchmarkBufferSec;
                    AutoRefreshMinSec = newMin;
                    AutoRefreshIntervalSec = newMin;

                    // Restart timer with the new interval
                    if (_autoRefreshTimer != null)
                    {
                        _autoRefreshTimer.Interval = TimeSpan.FromSeconds(newMin);
                    }

                    _log.Info($"Auto-refresh: benchmark {durationSec}s, clamped interval to {newMin}s");
                }
            }
        }
        catch
        {
            // Silently ignore auto-refresh errors to avoid flooding the UI with error dialogs
        }
        finally
        {
            // Re-arm in the FINALLY, not on the success path: a throwing RefreshAsync
            // would otherwise strand the countdown at 0 exactly like an un-re-armed skipped tick.
            _countdownRemaining = AutoRefreshCadence.NormalizeInterval(AutoRefreshIntervalSec, AutoRefreshMinSec);
            _isAutoRefreshing_InProgress = false;
        }
    }

    partial void OnSearchTextChanged(string value)
    {
        // When the USER cleared a real keyword (2+ characters to empty in one edit: select all,
        // Delete) while a selection that does NOT hold the stepped match is up, bring its first
        // row to the top -- the rule [LW-SEARCH-CLEAR-KEEP]. In every other case the grid simply
        // stays where it is: a keyword edit does not re-set its items.
        var previous = _previousSearchText;
        _previousSearchText = value;
        var keep = !_clearingSearchForNavigation && string.IsNullOrEmpty(value)
                   && previous.Trim().Length >= 2
            ? CaptureViewForSearchClear()
            : null;

        ApplySearch(value);

        if (keep != null)
            RestoreBookmarkView?.Invoke(keep.Value.Selected, keep.Value.Top, keep.Value.Keep);

        // Schedule a "remember this keyword" pass once typing settles. Only the
        // keyword the user pauses on is kept (longest-valid), so intermediate
        // prefixes typed on the way to it are never remembered. Clearing or a
        // sub-minimum keyword cancels any pending pass and schedules nothing.
        if (_disposed) return;
        _searchHistoryDebounce?.Dispose();
        _searchHistoryDebounce = null;
        if ((value?.Trim().Length ?? 0) < SearchKeywordHistory.MinLength) return;
        _searchHistoryDebounce = new Timer(
            _ => Dispatcher.UIThread.Post(FinalizeSearchKeyword),
            null, 700, Timeout.Infinite);
    }

    /// <summary>
    /// Commit the current search text to the keyword history if it's a valid,
    /// settled keyword (>= MinLength chars AND produced at least one match).
    /// Runs on the UI thread after the typing-debounce fires.
    /// </summary>
    private void FinalizeSearchKeyword()
    {
        if (_disposed) return;
        var k = SearchText?.Trim() ?? "";
        if (k.Length < SearchKeywordHistory.MinLength || SearchMatchCount <= 0) return;
        SearchKeywordHistory.Remember(SearchHistory, k);
    }

    /// <summary>
    /// Commit any pending (debounced) keyword immediately. Call this BEFORE
    /// clearing <see cref="SearchText"/> on a tab switch so a quick
    /// type-then-switch (within the debounce window) still remembers the keyword
    /// — a tab switch is itself a strong "settled" signal.
    /// </summary>
    public void FlushPendingSearchKeyword()
    {
        _searchHistoryDebounce?.Dispose();
        _searchHistoryDebounce = null;
        FinalizeSearchKeyword();
    }

    /// <summary>
    /// Clear the field-search keyword because the grid is navigating to DIFFERENT
    /// data (drill-down into a container, Back, Parent, breadcrumb, bookmark, the
    /// GWorld actor-list root, or a fresh walk) — a leftover filter no longer
    /// applies. The remembered-keyword history is flushed first so the keyword we
    /// were filtering by is kept, then the live text is cleared. No-op when the
    /// box is already empty. Deliberately NOT called from Refresh / auto-refresh
    /// (same object, refreshed values) so an active filter survives a refresh.
    /// Some navigation paths rebuild Fields directly and bypass UpdateDisplay
    /// (container drill-down, world root, synthetic-container re-hydration), so
    /// this is called at the navigation command entry points too, not only here.
    /// </summary>
    private void ClearFieldSearchForNavigation()
    {
        if (string.IsNullOrEmpty(SearchText)) return;
        FlushPendingSearchKeyword();
        _clearingSearchForNavigation = true;   // not the user clearing it: no view to keep
        try { SearchText = ""; }
        finally { _clearingSearchForNavigation = false; }
    }

    /// <summary>
    /// [LW-SEARCH-CLEAR-KEEP] The restore a user-cleared keyword asks for, or null when the view
    /// should simply stay where it is: nothing selected, or the selection holds the match ▲/▼
    /// last landed on. Otherwise the first selected row, in grid order,
    /// comes to the top. Row identity is name + offset, as every view restore here.
    /// </summary>
    private (List<BookmarkFieldRef> Selected, BookmarkFieldRef? Top, BookmarkFieldRef? Keep)? CaptureViewForSearchClear()
    {
        var selected = _selectedFieldsSnapshot.ToList();
        if (selected.Count == 0 && SelectedField != null)
            selected.Add(SelectedField);

        if (selected.Count == 0 || (_searchStepTarget != null && selected.Contains(_searchStepTarget)))
            return null;   // the grid does not move by itself: the view stays

        var refs = selected.Select(f => new BookmarkFieldRef(f.Name, f.Offset)).ToList();

        var first = Fields.FirstOrDefault(selected.Contains) ?? selected[0];
        var firstRef = new BookmarkFieldRef(first.Name, first.Offset);
        return (refs, firstRef, firstRef);
    }

    /// <summary>
    /// Stamp <see cref="LiveFieldValue.IsSearchMatch"/> across <paramref name="target"/>
    /// for <paramref name="query"/> and return the match count.
    /// <para>
    /// The matcher ONLY — none of the two side effects <see cref="ApplySearch"/> adds on
    /// top (the scroll-to-first-match, and the whole-collection swap that forces the
    /// DataGrid to re-realize rows). <see cref="UpdateDisplay"/> needs the matcher without
    /// either: it is installing brand-new row objects anyway, so the rows re-realize on
    /// their own, and the swap would reset the scroll position its in-place replacement
    /// exists to preserve.
    /// </para>
    /// <para>
    /// <c>internal</c> for the tests (InternalsVisibleTo): whether this step runs on a
    /// refresh is a fact about a pure function over a field list and needs no live pipe
    /// to pin.
    /// </para>
    /// </summary>
    internal static int MarkSearchMatches(IEnumerable<LiveFieldValue> target, string query)
    {
        // Space-separated terms are ANDed: each term must hit at least one of the
        // scanned fields (term-level AND, field-level OR) — the shared Object Tree
        // filter semantics. This stays a HIGHLIGHTER: matching rows are re-coloured
        // (IsSearchMatch), no rows are removed.
        var terms = ObjectTreeFilter.SplitTerms(query);

        // Require at least 2 characters — single char matches too broadly
        bool active = !string.IsNullOrWhiteSpace(query)
                      && query.Trim().Length >= 2
                      && terms.Length > 0;

        int count = 0;
        foreach (var f in target)
        {
            bool match = active
                && ObjectTreeFilter.MatchesAllTerms(
                    terms, f.Name, f.TypeName, f.DisplayValue, f.PtrClassName, f.StructTypeName);

            f.IsSearchMatch = match;
            if (match) count++;
        }
        return count;
    }

    private void ApplySearch(string query)
    {
        int count = MarkSearchMatches(Fields, query);
        SearchMatchCount = count;
        HasSearchResults = count > 0;

        if (string.IsNullOrWhiteSpace(query) || query.Trim().Length < 2)
        {
            _lastScrolledSearchText = "";
        }
        else
        {
            // Scroll to first match when search text changes and has results
            if (count > 0 && query != _lastScrolledSearchText)
            {
                _lastScrolledSearchText = query;
                ScrollToFirstSearchMatch?.Invoke();
            }
        }

        // No collection reset here: the tint is a style BOUND to IsSearchMatch
        // [LWREFRESH-2026-08-21], so nothing needs re-evaluating, and a reset would throw the
        // grid back to its first row and drop the selection -- on the first character typed, on
        // a clear, on every edit that did not end on a match to scroll to [LW-SEARCH-CLEAR-KEEP].
    }

    /// <summary>Move the selection to the next highlighted search match
    /// (down arrow). Wraps from the last match back to the first.</summary>
    [RelayCommand]
    private void NextSearchMatch() => NavigateSearchMatch(+1);

    /// <summary>Move the selection to the previous highlighted search match
    /// (up arrow). Wraps from the first match back to the last.</summary>
    [RelayCommand]
    private void PrevSearchMatch() => NavigateSearchMatch(-1);

    /// <summary>Step the selection through the highlighted search matches.
    /// Search only re-colours matching rows; this lets the user actually jump
    /// between them (setting SelectedField anchors the grid selection). When
    /// the current selection isn't a match, forward starts at the first match
    /// and backward at the last. Stepping wraps around both ends.</summary>
    private void NavigateSearchMatch(int direction)
    {
        if (!HasSearchResults) return;
        var matches = Fields.Where(f => f.IsSearchMatch).ToList();
        if (matches.Count == 0) return;

        int cur = SelectedField != null ? matches.IndexOf(SelectedField) : -1;
        int next = cur < 0
            ? (direction > 0 ? 0 : matches.Count - 1)
            : (cur + direction + matches.Count) % matches.Count;

        var target = matches[next];
        SelectedField = target;
        _searchStepTarget = target;   // "the record the search found", for a later keyword clear
        ScrollFieldIntoView?.Invoke(target);
    }

    /// <summary>
    /// The crumb a drill-down gesture was launched FROM, captured at gesture time so a
    /// post-await append can tell whether the spine it is about to grow is still the one
    /// the user was looking at.
    ///
    /// ⚠ Identity, not <c>Breadcrumbs.Count</c>. Back-then-Forward, and Back-then-a-different-drill,
    /// both restore the count while changing the parent — a count check passes and the
    /// corruption lands anyway. Crumbs are re-used BY IDENTITY across Back/Forward
    /// (LiveWalkerForwardNavTests asserts <c>Assert.Same(leaf, vm.Breadcrumbs[1])</c>), so
    /// reference equality is exactly the right test.
    ///
    /// ⚠ <c>null</c> means "no expectation", and it is a legitimate answer, not a missing one.
    /// Two of the three <see cref="NavigateToAsync"/> callers re-root the walker with
    /// <c>Breadcrumbs.Clear()</c> first (Game Engine start, and the Go box / bookmark /
    /// cross-tab "Open in Live Walker" handoff) — they have no parent to be stale against,
    /// and making this parameter demand one would silently kill every one of those paths.
    /// The parameter is required-but-nullable so a new caller has to state which it is.
    /// </summary>
    private BreadcrumbItem? CurrentCrumb => Breadcrumbs.Count > 0 ? Breadcrumbs[^1] : null;

    private bool IsStillOnParent(BreadcrumbItem? expectedParent)
        => expectedParent is null || ReferenceEquals(CurrentCrumb, expectedParent);

    /// <summary>
    /// The crumb the rendered <see cref="Fields"/> belong to. [A4-NAV-BACKFIRST-GRAFT]
    /// </summary>
    /// <remarks>
    /// <para>Back, a breadcrumb jump, Forward and Parent change the spine FIRST and then await their
    /// walk, and the grid keeps showing the level just left until it lands. Unchecked, a drill of one
    /// of those rows would capture the NEW crumb as its parent (<see cref="CurrentCrumb"/> at gesture
    /// time), pass the gesture-time check (<see cref="IsStillOnParent"/>), and graft the old level's offset under the new parent —
    /// into CE XML, CSX, the AA script and a saved bookmark.</para>
    /// <para>Stamped by EVERY site that repopulates the grid — <see cref="UpdateDisplay"/>,
    /// <see cref="PopulateFromWorld"/> and the DataTable / Array / Map / Set views, which bypass
    /// it — and cleared with the grid. Compared by REFERENCE: crumbs are re-used by identity across
    /// Back and Forward, so identity is exactly "the same level".</para>
    /// </remarks>
    private BreadcrumbItem? _renderedCrumb;

    /// <summary>A row that is ON SCREEN but was rendered for a level the spine has already left. A
    /// row that is not in <see cref="Fields"/> makes no claim about the grid (a programmatic drill
    /// of a row it built itself), so only rendered rows are checked.</summary>
    private bool IsRowOfALevelAlreadyLeft(LiveFieldValue field)
        => IsGridBehindSpine && Fields.Contains(field);

    /// <summary>The grid shows rows rendered for a crumb the spine has already LEFT: a spine-first
    /// navigation (Back, a jump, Forward, Parent, a re-root) whose walk has not landed — or failed.
    /// A null stamp makes no claim: nothing was rendered, or the rows are a rootless leftover of a
    /// failed re-root (<see cref="ReleaseLeftoverGrid"/>).</summary>
    private bool IsGridBehindSpine => _renderedCrumb != null && !ReferenceEquals(_renderedCrumb, CurrentCrumb);

    private void RefuseRowOfALevelAlreadyLeft(LiveFieldValue field, string gesture)
    {
        // True in both states: the new view may still be loading, or its load may have failed.
        StatusText = $"'{field.Name}' belongs to a view you have navigated away from — wait for the new view to load (if it failed, click a breadcrumb), then try again.";
        _log.Info($"NAV✕{gesture} {field.Name} refused: its row was rendered for a level the spine already left | BC={FormatBreadcrumbTrace()}");
    }

    /// <summary>
    /// For the commands that combine the CURRENT spine with the grid — Copy CE XML (all rows),
    /// Copy CE Field (the selection), CSX, Save Bookmark (the rendered level's address, class,
    /// selection and anchor): refuse while the grid is behind the spine, or the output pairs the
    /// new spine with the old level's rows. [A4-NAV-BACKFIRST-GRAFT]
    /// </summary>
    private bool RefuseWhileGridBehindSpine(string what)
    {
        if (!IsGridBehindSpine) return false;
        StatusText = $"{what}: not done — the view still shows a level you have navigated away from. Wait for the new view to load, then try again.";
        _log.Info($"{what} refused: the grid belongs to a crumb the spine already left | BC={FormatBreadcrumbTrace()}");
        return true;
    }

    /// <summary>[CEXML-DEFINITION-VIEW-AS-DATA] For the commands that read a row's memory or export the rows as data:
    /// refuse on a definition view, whose rows are a type's layout and whose address is the type object's own.</summary>
    private bool RefuseOnDefinitionView(string what)
    {
        if (!_isDefinitionView) return false;
        StatusText = DefinitionNoDataText(what);
        _log.Info($"{what} refused: {CurrentAddress} is a type definition, not an instance");
        return true;
    }

    /// <summary>
    /// A spine-first navigation's walk has landed, but the spine moved on meanwhile (another
    /// navigation was pressed while it loaded). Rendering now would install this walk's rows and
    /// stamp them as the NEWER crumb's — the graft again, through the stamp itself. The later
    /// navigation owns the grid, so this render is dropped. [A4-NAV-BACKFIRST-GRAFT]
    /// </summary>
    private bool RenderSuperseded(BreadcrumbItem target, string what)
    {
        if (ReferenceEquals(CurrentCrumb, target)) return false;
        _log.Info($"NAV✕{what} render discarded: the spine moved during the walk | BC={FormatBreadcrumbTrace()}");
        return true;
    }

    /// <summary>Ticket for <see cref="ReleaseLeftoverGrid"/>: bumped by every re-root that clears the
    /// spine, so an older re-root's failure cannot release a newer one's guard.</summary>
    private int _reRootGen;

    /// <summary>
    /// A re-root that FAILED after clearing the spine (a Go-box typo, an address the DLL rejects, a
    /// GameEngine start whose walk threw) leaves the previous rows on screen with no crumb at all.
    /// That is no graft risk — a drill there re-roots at the pointee — so declare
    /// the rows a rootless leftover instead of refusing every click until a Refresh.
    /// </summary>
    private void ReleaseLeftoverGrid(int reRootGen)
    {
        if (reRootGen == _reRootGen && Breadcrumbs.Count == 0) _renderedCrumb = null;
    }

    private async Task NavigateToAsync(string addr, string label, int fieldOffset, string fieldName,
                                       bool isPointer, BreadcrumbItem? expectedParent, bool isHandleHop = false)
    {
        var result = await _dump.WalkInstanceAsync(addr, arrayLimit: ArrayLimit, previewLimit: PreviewLimit, fillGaps: FillGaps);
        result = await AutoFillGapsRetryAsync(result, addr);

        // The walk above can take seconds. If the user went Back / Forward / jumped a
        // breadcrumb meanwhile, appending here grafts this object onto a DIFFERENT
        // parent, and the resulting crumb's FieldOffset belongs to a spine that no
        // longer exists — which then ships into CE XML, CSX and a persisted bookmark.
        if (!IsStillOnParent(expectedParent))
        {
            StatusText = $"Navigation superseded — '{fieldName}' was discarded (you moved while it loaded).";
            _log.Info($"NAV✕ {fieldName} addr={addr} discarded: parent changed during the walk");
            return;
        }

        var displayName = !string.IsNullOrEmpty(result.Name) ? result.Name : label;
        Breadcrumbs.Add(new BreadcrumbItem
        {
            Address = addr,
            Label = displayName,
            FieldOffset = fieldOffset,
            FieldName = fieldName,
            TargetClassName = result.ClassName,
            IsPointerDeref = isPointer,
            IsHandleHop = isHandleHop,
        });

        _log.Info($"NAV→ {fieldName} addr={addr} off={FormatCrumbOffset(fieldOffset)} ptr={isPointer}"
                + $"{(isHandleHop ? " handle" : "")} | BC={FormatBreadcrumbTrace()}");
        UpdateDisplay(result);
    }

    /// <summary>
    /// Auto-enable Guess? (fill_gaps) when a walk returns no reflected field but PropertiesSize
    /// indicates data exists. This gives users raw byte analysis instead of an
    /// empty panel for structs/objects with no reflected UPROPERTY fields — e.g. a
    /// USTRUCT whose members lack UPROPERTY, so its ChildProperties chain is empty
    /// (UE still reflects the type + size, but not the individual fields).
    /// Only triggers when the FillGaps toggle is off (avoids double-fill_gaps).
    ///
    /// Rather than silently filling behind an UNCHECKED toggle (confusing — the user
    /// sees guessed rows but the checkbox says off), this CHECKS the Guess? toggle
    /// (via SetFillGapsSilently, so it doesn't fire a second re-walk) and re-walks
    /// with gap-filling. The checkbox now reflects reality; the user can uncheck it.
    /// Once on, subsequent walks fill gaps directly so this path stops triggering.
    ///
    /// Threshold is PropertiesSize &gt; 0 (any non-empty layout). A real UObject's
    /// PropertiesSize always includes its header (~0x28+), and the DLL's gap-fill
    /// clamps guesses to [header, PropertiesSize), so a header-only UObject still
    /// yields no guessed rows — nothing is fabricated. A higher floor (&gt; 0x30, say)
    /// would silently exclude small raw structs (e.g. a 36-byte / 0x24 struct), leaving
    /// the grid AND Copy CE XML / CE Field empty for them.
    /// </summary>
    private async Task<InstanceWalkResult> AutoFillGapsRetryAsync(
        InstanceWalkResult result, string addr, string? classAddr = null)
    {
        // Never auto-retry a stale/recycled object: the DLL already judged its
        // class pointer garbage. Firing fill_gaps on it asks the walker to guess
        // types across a bogus multi-hundred-MB PropertiesSize, which wedges the
        // single-threaded pipe. The DLL caps this too, but bail here so we don't
        // even send it.
        if (GoneVerdict(result) is { } verdict)   // nothing to guess on any of them
        {
            _log.Warn($"Skipping fill_gaps auto-retry for {addr}: {verdict}");   // [WALK-NULLCLASS-SILENT]
            return result;
        }

        // Mirrors the DLL's kMaxGapFillBytes (1 MB) — the GAP-FILL WORK cap, not a
        // plausibility bound, whatever the name says. Above it the DLL walks the class
        // but skips the guessed rows, so asking it to retry with fill_gaps buys
        // nothing. (SANEPROPS-2026-08-26)
        const int MaxSanePropertiesSize = 1 * 1024 * 1024;
        // A synthetic row is one the DLL recognised by shape, not a reflected field: an owner whose walk is only that
        // row is as unexplained as one with no rows at all.
        if (result.Fields.All(f => f.IsSynthetic) && result.PropertiesSize > 0
            && result.PropertiesSize <= MaxSanePropertiesSize && !FillGaps)
        {
            _log.Info($"Auto fill_gaps: 0 reflected fields but propsSize={result.PropertiesSize}, auto-checking Guess? + retrying with fill_gaps for {addr}");
            SetFillGapsSilently(true);
            result = await _dump.WalkInstanceAsync(addr, classAddr,
                arrayLimit: ArrayLimit, previewLimit: PreviewLimit, fillGaps: true);
        }
        return result;
    }

    /// <summary>Format breadcrumb trail for debug logging.</summary>
    private string FormatBreadcrumbTrace()
    {
        if (Breadcrumbs.Count == 0) return "(empty)";
        var parts = new List<string>(Breadcrumbs.Count);
        foreach (var bc in Breadcrumbs)
        {
            var flags = bc.IsContainerView ? "C" : bc.IsHandleHop ? "H" : bc.IsPointerDeref ? "P" : "S";
            parts.Add($"{bc.FieldName ?? bc.Label}({flags},{FormatCrumbOffset(bc.FieldOffset)},{bc.Address?[^4..]})");
        }
        return string.Join(" > ", parts);
    }

    [RelayCommand]
    private async Task GenerateInvokeScriptAsync(FunctionInfoModel? func)
    {
        if (func == null || string.IsNullOrEmpty(FunctionsClassName)) return;
        if (RefusedWhileFunctionsLoad(FuncGenScriptLabel)) return;

        try
        {
            ClearStatus();
            var script = InvokeScriptGenerator.Generate(FunctionsClassName, func.Name, func);
            var description = $"Invoke: {FunctionsClassName}::{func.Name}";

            // Sample availability before send so we can distinguish 'pipe
            // broke mid-send' (was available, now isn't) from 'never
            // configured / CE not running' (was already false). Note:
            // this command is also IsEnabled-bound to IsAobMakerAvailable
            // in the AXAML, so wasAvailable=false here would only happen
            // if the user clicked between availability flips -- the
            // clipboard fallback below still produces a usable script.
            bool wasAvailable = _aobMaker?.IsAvailable ?? false;
            if (_aobMaker != null && wasAvailable)
            {
                var sent = await _aobMaker.CreateAAScriptAsync(description, script, autoActivate: false);
                if (sent)
                {
                    _log.Info($"Invoke script sent to CE: {description}");
                    StatusText = $"Invoke script created in CE: {func.Name}";
                    if (_aobMaker != null) ApplyAobMakerProbe(_aobMaker.IsAvailable);
                    return;
                }
            }

            // Fallback: copy as paste-able CE memory-record XML (a bare AA body
            // can't be pasted into a CE record — wrap it, same as the Global-Pointer
            // records). If we thought CE was present (button shouldn't have been
            // clickable then), surface a pipe-broken warning too.
            if (!await Helpers.ClipboardDelivery.TryAsync(_platform,
                    Services.CheatTableBuilder.WrapAaScriptXml(description, script)))
            {
                if (_aobMaker != null) ApplyAobMakerProbe(_aobMaker.IsAvailable);
                SetError(Helpers.ClipboardDelivery.FailureText("the invoke script"));
                _log.Warn($"Invoke script for {func.Name} could not be delivered - AOBMaker " +
                          "did not take it AND the clipboard refused the write");
                return;
            }
            if (_aobMaker != null) ApplyAobMakerProbe(_aobMaker.IsAvailable);
            StatusText = wasAvailable
                ? $"⚠ AOBMaker pipe broke (CE closed?) — invoke script copied as CE XML (paste into CE's address list)"
                : $"Invoke script copied as CE XML — paste into CE's address list ({func.Name})";
            _log.Info($"Invoke script copied as CE XML: {description} (wasAvailable={wasAvailable})");
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error($"Failed to generate invoke script for {func.Name}", ex);
        }
    }

    [RelayCommand]
    private async Task InvokeViaPipeAsync(FunctionInfoModel? func)
    {
        if (func == null || string.IsNullOrEmpty(CurrentAddress)) return;
        if (RefusedWhileFunctionsLoad(FuncPipeInvokeLabel)) return;

        try
        {
            ClearStatus();

            if (Avalonia.Application.Current?.ApplicationLifetime is not
                Avalonia.Controls.ApplicationLifetimes.IClassicDesktopStyleApplicationLifetime desktop
                || desktop.MainWindow is not { } owner)
                return;

            var inputParams = func.InputParams.ToList();

            // Dialog owns the entire invoke lifecycle:
            // - Shows input fields (or "no params" message)
            // - FIRE button calls InvokeFunctionAsync internally
            // - Copy AA Script button bakes current values via BakedScriptGenerator
            //   and pushes to AOBMaker / clipboard
            // - Decoded results shown inline (return values, out params)
            // - Returns "ok" on Close, null on Cancel
            var dialog = new Views.InvokeParamDialog(
                FunctionsClassName, func.Name, inputParams, func.Parameters.ToList(), func.ParmsSize,
                CurrentAddress, _dump, _engineState?.UEVersion ?? 0,
                aobMaker: _aobMaker, platform: _platform,
                mode: Views.InvokeDialogMode.PipeInvoke,
                // [LW-CONTAINER-VIEW-CLASSNAME-ACTIONS] The class these rows were read from: the dialog outlives this
                // view, and its every FIRE is refused if the object at the address is of another class by then.
                expectClassAddr: _currentClassAddr);

            var dialogResult = await dialog.ShowDialog<string?>(owner);

            StatusText = dialogResult == "ok"
                ? $"Invoke dialog closed: {FunctionsClassName}::{func.Name}"
                : $"Invoke cancelled: {func.Name}";

            _log.Info($"Pipe invoke dialog {(dialogResult == "ok" ? "completed" : "cancelled")}: " +
                      $"{FunctionsClassName}::{func.Name} inst={CurrentAddress}");
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error($"Failed to invoke {func?.Name} via pipe", ex);
        }
    }

    /// <summary>
    /// Third UFunction-row button: opens the InvokeParamDialog in
    /// CopyBakedScript mode (FIRE hidden) so the user can fill the form
    /// and ship a non-interactive AA Script for inclusion in their .CT.
    /// For zero-param functions the dialog is skipped -- the script is
    /// generated immediately from an empty BakedParamValue list.
    /// </summary>
    [RelayCommand]
    private async Task CopyBakedScriptAsync(FunctionInfoModel? func)
    {
        if (func == null || string.IsNullOrEmpty(FunctionsClassName)) return;
        if (RefusedWhileFunctionsLoad(FuncCopyBakedLabel)) return;

        try
        {
            ClearStatus();

            var inputParams = func.InputParams.ToList();
            var hasReturn = func.Parameters.Any(p => p.IsReturn);

            // Fast-path: TRULY trivial functions only (no inputs AND no return).
            // For functions that return a value but take no inputs (e.g.
            // KismetSystemLibrary::GetGameName, KismetMathLibrary::GetPI),
            // we MUST show the dialog so the Verify Return Value toggle is
            // reachable -- otherwise the user has no way to print/inspect
            // what the function actually returned.
            if (inputParams.Count == 0 && !hasReturn)
            {
                var script = Services.BakedScriptGenerator.Generate(
                    FunctionsClassName, func.Name, Services.BakedScriptGenerator.BakedParmsSize(func),
                    Array.Empty<Models.BakedParamValue>());
                var description = $"Invoke (baked, no args): {FunctionsClassName}::{func.Name}";
                // Sample availability BEFORE the send so we can distinguish
                // 'pipe broke mid-send' (was available, now isn't) from
                // 'not configured' (was already false).
                bool wasAvailable = _aobMaker?.IsAvailable ?? false;
                bool sentToCe = false;
                if (_aobMaker != null && wasAvailable)
                    sentToCe = await _aobMaker.CreateAAScriptAsync(description, script, autoActivate: false);
                bool copied = false;
                if (!sentToCe)
                    copied = await Helpers.ClipboardDelivery.TryAsync(_platform,
                        Services.CheatTableBuilder.WrapAaScriptXml(description, script));
                if (!sentToCe && !copied)
                {
                    SetError(Helpers.ClipboardDelivery.FailureText("the AA script"));
                    _log.Warn($"Baked AA Script (no args) for {FunctionsClassName}::{func.Name} " +
                              "reached neither CE nor the clipboard");
                    return;
                }
                // Sync the VM-level flag from whatever the bridge ended up at,
                // so the Notes column reflects post-send reality on the next
                // repaint.
                if (_aobMaker != null) ApplyAobMakerProbe(_aobMaker.IsAvailable);

                StatusText = sentToCe
                    ? $"AA Script created in CE: {func.Name}"
                    : wasAvailable
                        ? $"⚠ AOBMaker pipe broke (CE closed?) — script copied as CE XML (paste into CE's address list)"
                        : $"AOBMaker not connected — script copied as CE XML, paste into CE's address list ({func.Name})";
                _log.Info($"Baked AA Script (no args) {(sentToCe ? "sent to CE" : "to clipboard")}: " +
                          $"{FunctionsClassName}::{func.Name} (wasAvailable={wasAvailable})");
                return;
            }

            if (Avalonia.Application.Current?.ApplicationLifetime is not
                Avalonia.Controls.ApplicationLifetimes.IClassicDesktopStyleApplicationLifetime desktop
                || desktop.MainWindow is not { } owner)
                return;

            var dialog = new Views.InvokeParamDialog(
                FunctionsClassName, func.Name, inputParams, func.Parameters.ToList(), func.ParmsSize,
                CurrentAddress, _dump, _engineState?.UEVersion ?? 0,
                aobMaker: _aobMaker, platform: _platform,
                mode: Views.InvokeDialogMode.CopyBakedScript);

            var dialogResult = await dialog.ShowDialog<string?>(owner);

            StatusText = dialogResult == "ok"
                ? $"AA Script ready: {FunctionsClassName}::{func.Name}"
                : $"AA Script export cancelled: {func.Name}";

            _log.Info($"CopyBakedScript dialog {(dialogResult == "ok" ? "completed" : "cancelled")}: " +
                      $"{FunctionsClassName}::{func.Name}");
        }
        catch (Exception ex)
        {
            SetError(ex);
            _log.Error($"Failed to generate baked script for {func?.Name}", ex);
        }
    }

    /// <summary>
    /// Empty the displayed node — fields, breadcrumb spine, header + parent info —
    /// so a FAILED Locate-in-GWorld doesn't leave the previous object on screen
    /// looking like the result. The caller sets StatusText with the reason after.
    /// (Inverse of <see cref="UpdateDisplay"/>.)
    /// </summary>
    private void ClearDisplayedNode()
    {
        Fields.Clear();   // fires OnFieldsRebuilt -> clears any stranded IsEditing latch
        _renderedCrumb = null;   // [A4-NAV-BACKFIRST-GRAFT]
        _isDefinitionView = false;
        Breadcrumbs.Clear();
        SelectedField = null;
        HasData = false;
        ShowCeXml = false;
        CurrentObjectName = "";
        CurrentClassName = "";
        CurrentAddress = "";
        CurrentOuterAddr = "";
        CurrentOuterName = "";
        CurrentOuterClassName = "";
        HasParent = false;
    }

    /// <param name="clearFieldSearch">When true (every navigation — drill-down,
    /// Back, Parent, Go, breadcrumb, bookmark, start), clear the field-search
    /// keyword: the grid is now showing DIFFERENT data so a leftover filter no
    /// longer applies. Refresh / auto-refresh pass false (same object, refreshed
    /// values) so the active filter survives a refresh. The remembered-keyword
    /// history (LRU) is flushed first, then the live text is cleared.</param>
    /// <param name="restampRenderedCrumb">Record these rows as the current crumb's (every
    /// navigation). False only for a Refresh, which re-walks what is already rendered.
    /// [A4-NAV-BACKFIRST-GRAFT]</param>
    private void UpdateDisplay(InstanceWalkResult result, bool clearFieldSearch = true,
                               bool restampRenderedCrumb = true)
    {
        // [P4-OTHER-INSTANCE] WHICH object is on screen now, captured before the header below is
        // overwritten: the in-place branch further down may reuse the rows only for this same
        // object. Both class halves are kept: _currentClassAddr is the class whose functions are
        // listed, which on a view rendered without a walk is not the class named on screen.
        var prevAddr      = ParseHexAddr(CurrentAddress);
        var prevClassName = CurrentClassName;
        var prevClassAddr = _currentClassAddr;
        _enumNamesFailed |= result.EnumNamesFailed;   // [CEXPORT-ENUMNAMES-NOTE]

        if (clearFieldSearch)
            ClearFieldSearchForNavigation();

        CurrentObjectName = result.Name;
        CurrentClassName = result.ClassName;
        CurrentAddress = result.Address;
        // [LW-BACK-CONTAINER-HEADER-ADDR] With the address, not at the end: the pending scroll hint below can open a
        // container of this object inside this call, and the drill records the class on screen as the view's owner.
        _currentClassAddr = result.ClassAddr;
        FunctionsClassName = result.ClassName;
        HasData = true;   // OnHasDataChanged retires any failure banner once data shows
        ShowCeXml = false;

        // Update parent (Outer) info
        CurrentOuterAddr = result.OuterAddr;
        CurrentOuterName = result.OuterName;
        CurrentOuterClassName = result.OuterClassName;
        HasParent = !string.IsNullOrEmpty(result.OuterAddr) && result.OuterAddr != "0x0";

        // Inline structs are not UObjects — they don't have OuterPrivate or FName at
        // the UObject::Name offset. The DLL reads garbage when walking a struct address
        // as if it were a UObject, producing corrupted name strings.
        // Override CurrentObjectName with the breadcrumb label (set from field metadata
        // during navigation) and disable the Parent button / clear Outer info.
        if (Breadcrumbs.Count > 0 && IsInlineStructCrumb(Breadcrumbs[^1]))
        {
            CurrentObjectName = Breadcrumbs[^1].Label;
            HasParent = false;
            CurrentOuterAddr = "";
            CurrentOuterName = "";
            CurrentOuterClassName = "";
        }

        // Track whether this is a definition view (schema-only, no live values)
        _isDefinitionView = result.IsDefinition;

        // Stale object: the DLL judged the class pointer recycled/garbage (the
        // instance was freed and its memory slot reused — common after returning
        // to Live Walker from a long Snapshot / Class-Pivot pass on the same
        // address). The field grid is empty; surface why instead of showing a
        // silently-blank grid, and never auto-retry fill_gaps on it.
        if (result.IsUnreadable)
        {
            // [P1-WALK-UNREADABLE] The DLL could not even read the object's header -- freed, most likely. Say so
            // rather than leave the grid silently blank.
            StatusText = UnreadableText;
            _log.Warn($"UpdateDisplay: unreadable object at {result.Address} — nothing walked");
        }
        else if (result.IsNoHeader)
        {
            // [WALK-NULLCLASS-SILENT] The header names no readable class. Not "freed" and not stale's implausible
            // PropertiesSize: the Go box takes any address, and this one may never have been an object.
            StatusText = NoHeaderText;
            _log.Warn($"UpdateDisplay: no UObject header at {result.Address} (ClassPrivate null or unreadable) — nothing walked");
        }
        else if (result.IsStale)
        {
            StatusText = StaleText;
            _log.Warn($"UpdateDisplay: stale/recycled object at {result.Address} (implausible PropertiesSize) — fields unavailable");
        }
        else if (result.GapFillSkipped)
        {
            // Informational, not a warning: the fields ARE complete. Only the
            // speculative guessed rows are missing. (SANEPROPS-2026-08-26)
            StatusText = "ℹ This class is too large to guess raw bytes for — "
                       + "the reflected fields below are complete.";
            _log.Info($"UpdateDisplay: gap-fill skipped at {result.Address} "
                    + $"(PropertiesSize={result.PropertiesSize}) — reflected fields are complete");
        }
        else if (result.IsDefinition)
        {
            StatusText = DefinitionViewText;
        }

        // Compute absolute field addresses
        ulong baseAddr = 0;
        try
        {
            if (!string.IsNullOrEmpty(result.Address))
                baseAddr = Convert.ToUInt64(result.Address.Replace("0x", "").Replace("0X", ""), 16);
        }
        catch { /* ignore parse failures */ }

        // Update fields. A refresh of the same object with the same row layout copies the fresh
        // values onto the existing rows, which keeps the DataGrid's scroll position; anything
        // else is a full clear+rebuild (the gate is below).
        var newFields = RowsToShow(result);
        foreach (var f in FixedArrays.WithElements(result.Fields))
        {
            // [CEXML-DEFINITION-VIEW-AS-DATA] A definition's offsets are a type's layout: at the type object's address
            // they land on its own fields, and every action keyed on FieldAddress (edit, freeze, Hex, +CE) would hit them.
            if (baseAddr != 0 && !result.IsDefinition)
                f.FieldAddress = $"0x{baseAddr + (ulong)f.Offset:X}";
        }

        // Re-apply the field-search highlight to the NEW row objects.
        //
        // Refresh / auto-refresh pass clearFieldSearch:false precisely so the keyword
        // survives — but these are fresh LiveFieldValue instances whose IsSearchMatch
        // defaults to false. Without a re-run, highlights would vanish on every refresh
        // while SearchMatchCount and the ↑/↓ match-stepper would keep advertising the
        // previous walk's N matches.
        //
        // Marked on the new rows BEFORE they are installed, so a rebuild adds them already
        // flagged; the in-place branch below re-marks the rows it keeps.
        //
        // When clearFieldSearch is true, ClearFieldSearchForNavigation above has already
        // emptied SearchText, so this correctly clears the flags and zeroes the counts.
        int searchMatches = MarkSearchMatches(newFields, SearchText);
        SearchMatchCount = searchMatches;
        HasSearchResults = searchMatches > 0;

        // [P4-OTHER-INSTANCE] [P4-GUESS-SHIFT] The rows may be reused ONLY for the same object
        // with the same row layout. The copy below takes the values; every member it does not take
        // is `init` and stays whatever the FIRST walk said -- StructDataAddr among them, which is
        // absolute (instance + offset). A looser gate ("same count, same first name") would let:
        //   - opening instance B of a class already on screen keep A's rows, so drilling or
        //     editing B's struct walks and WRITES A's memory in the running game;
        //   - with Guess? on, guessed rows re-derived from the bytes move at an equal count,
        //     so every row between two gaps shows its neighbour's value and address, editable.
        // The address alone does not identify the object: an inline struct at offset 0 shares its
        // owner's address, and a freed slot can be reused by another class -- hence the class too.
        // Everything else takes the rebuild below; a jump to the top when the object changes is
        // the honest cost.
        // [DATATABLE-REFRESH-REBUILD] A DataTable's RowMap row is the UI's own and no walk returns it: it stays, last,
        // with what it shows, until the row read below brings its new values or fails.
        var rowMap = ShownRowMap();
        bool sameRows = IsSameObject(prevAddr, prevClassName, prevClassAddr, baseAddr, result)
                        && HasSameRowLayout(Fields, newFields, Fields.Count - (rowMap == null ? 0 : 1));
        if (sameRows)
        {
            // Same object, same layout — copy the fresh values ONTO the existing rows.
            //
            // ⚠ NOT `Fields[i] = newFields[i]`, which does not preserve the scroll position: the
            // DataGridCollectionView splits each indexer assignment into Remove+Add and the grid
            // ends up EXACTLY ONE ROW higher per Refresh, cumulatively. [LWREFRESH-2026-08-21]
            //
            // Nor the alternatives: a single Clear+Add (one Reset) jumps the grid to the TOP,
            // which is worse; and restoring a captured anchor afterwards cannot work at all,
            // because ScrollIntoView means "make visible", not "put at top", and is a no-op for
            // a drift smaller than the viewport.
            //
            // The rows keep their identity, so the collection raises nothing and the grid does not
            // move. LiveFieldValue is observable for exactly the members that can differ between
            // two walks of the same object, which is what repaints the cells.
            for (int i = 0; i < newFields.Count; i++)
                Fields[i].CopyLiveValuesFrom(newFields[i]);

            // The marker above ran over newFields, which are now discarded, so re-run it over the
            // rows the grid is actually showing. Not optional and not merely tidy: clearing the
            // keyword marks zero matches on newFields while the surviving rows would keep their
            // old flags, leaving a highlight on rows that no longer match anything. The count is
            // these rows' too: a kept row keeps its type label, which a guessed row's fresh one can
            // differ from by its "?". [LEAD-LW-INPLACE-SEARCHCOUNT]
            searchMatches = MarkSearchMatches(Fields, SearchText);
            SearchMatchCount = searchMatches;
            HasSearchResults = searchMatches > 0;

            // This loop raises no Replace notification, so OnFieldsRebuilt does not clear the
            // editing latch; clear it here. A stranded `true` vetoes every auto-refresh tick for
            // the rest of the session, silently, and that is a far worse failure than ending an
            // edit a beat early.
            //
            // ⚠ It may be over-cautious rather than necessary: Avalonia tears an open editor down
            // without raising CellEditEnded when the ROW OBJECT is replaced, and this loop does not
            // replace it. Whether the editor survives a value copy is unverified, so this keeps
            // the safe behaviour.
            IsEditing = false;
        }
        else
        {
            // A different object, or a different layout — full rebuild
            Fields.Clear();
            foreach (var f in newFields)
                Fields.Add(f);
        }

        // [A4-NAV-BACKFIRST-GRAFT] These rows now belong to the current crumb. Before the pending
        // scroll hint below: its auto-drill (TryDrillIntoMatchedContainer) checks this stamp.
        if (restampRenderedCrumb) _renderedCrumb = CurrentCrumb;

        // Apply pending scroll-to-field hint (e.g. set by OpenReferenceOwner).
        // Setting SelectedField alone does NOT scroll the DataGrid — Avalonia's
        // DataGrid only auto-scrolls on user-driven selection. Raise the
        // ScrollToFieldRequested event so the View calls ScrollIntoView, the
        // same path used by edit-commit and inline drill navigation.
        if (!string.IsNullOrEmpty(_pendingScrollFieldName))
        {
            var hint = _pendingScrollFieldName;
            _pendingScrollFieldName = null;
            var hit = Fields.FirstOrDefault(f => f.Name == hint) ?? ShowFixedElement(f => f.Name == hint);
            if (hit != null)
            {
                SelectedField = hit;
                ScrollToFieldRequested?.Invoke(hint);
                _log.Info($"UpdateDisplay: auto-scrolled to '{hint}' (pending scroll hint)");
                TryDrillIntoMatchedContainer(hit);
            }
            else
            {
                _log.Info($"UpdateDisplay: pending scroll hint '{hint}' not found in field list");
                // Drop the drill hint too — without the container field we
                // have nothing to drill into.
                _pendingDrillElementIndex = -1;
            }
        }
        else if (_pendingScrollFieldOffset is int wantOffset)
        {
            // Value Search cross-nav: match the owning property row by byte
            // offset (names aren't unique). Lands on the container row for a
            // map/array/set hit; TryDrillIntoMatchedContainer then drills to
            // the matched element when the display name carried a "[N]".
            _pendingScrollFieldOffset = null;
            ScrollToFieldByOffset(wantOffset);
        }

        // Load the class's functions asynchronously. Track
        // the in-flight task so cross-tab navigators (e.g. Interesting
        // Funcs -> Live) can await it before calling
        // TrySelectFunctionByName -- otherwise the call races with the
        // function-list population and the row never gets selected.
        // [LW-BACK-CONTAINER-HEADER-ADDR] Another class: the rows shown are stale from now (see MarkFunctionsStale).
        if (!string.Equals(prevClassAddr, result.ClassAddr, StringComparison.Ordinal)) MarkFunctionsStale();
        _pendingFunctionsLoad = LoadFunctionsAsync(result.ClassAddr);

        // DataTable detection: if this is a DataTable, fetch rows and inject synthetic RowMap field.
        // Record what the view is now, so the fire-and-forget load can detect a
        // navigation that happened during its round-trip.
        // The rows on screen can be opened until the new ones land.
        if (!sameRows || rowMap == null) _cachedDataTableRows = null;
        if (LooksLikeDataTable(result) && !string.IsNullOrEmpty(result.Address))
        {
            LastRowMapLoad = new RowMapLoadStart(result.Address, Breadcrumbs.Count, CurrentCrumb);
            _ = TryLoadDataTableRowsAsync(LastRowMapLoad);
        }
    }

    /// <summary>[DATATABLE-SUBCLASS-2026-12-23] A UDataTable or something derived from it (a composite table, a game's
    /// own). The walk does not say what a class derives from, but every such object has the RowStruct reference; the
    /// DLL checks the ancestry and refuses anything else that happens to have one.</summary>
    private static bool LooksLikeDataTable(InstanceWalkResult result)
        => result.ClassName == "DataTable" || result.Fields.Any(f => f is { Name: "RowStruct", TypeName: "ObjectProperty" });

    /// <summary>
    /// The object <see cref="UpdateDisplay"/> is about to show is the one already on screen: the
    /// same address AND the same class. [P4-OTHER-INSTANCE]
    /// </summary>
    /// <remarks>
    /// Compared numerically, so two spellings of one address agree. An unparseable or empty address
    /// on either side is "not the same" -- the safe answer, which costs a rebuild. The class address
    /// is compared only when both sides have one; the class NAME always is, because a container or
    /// DataTable view shares its owner's address AND class address under a class name of its own, and
    /// the GWorld view has no class address at all.
    /// </remarks>
    private static bool IsSameObject(ulong prevAddr, string prevClassName, string prevClassAddr,
                                     ulong newAddr, InstanceWalkResult result)
    {
        if (prevAddr == 0 || prevAddr != newAddr) return false;
        if (!string.Equals(prevClassName, result.ClassName, StringComparison.Ordinal)) return false;
        ulong prevClass = ParseHexAddr(prevClassAddr), newClass = ParseHexAddr(result.ClassAddr);
        return prevClass == 0 || newClass == 0 || prevClass == newClass;
    }

    /// <summary>
    /// Every row lines up: the same <c>Name</c>, <c>Offset</c>, <c>TypeName</c>, <c>Size</c> and
    /// guessed-ness at every index of the first <paramref name="shownCount"/> shown -- not just the same count and first
    /// name. [P4-GUESS-SHIFT]
    /// </summary>
    /// <remarks>
    /// <para>Guess? rows are re-derived from the bytes on every walk (padding-run length, a pointer
    /// vs two int32s, a float at 0.0 turning into padding) and sorted in among the reflected rows by
    /// offset, so an equal count does not mean the rows line up. On a noisy Guess? object with Auto
    /// on, a real layout change jumps the grid to the top; that is strictly better than an
    /// editable row pointing at its neighbour.</para>
    /// <para>⚠ A guessed row's <c>TypeName</c> is compared WITHOUT its trailing <c>?</c>. The DLL
    /// sets that suffix from the VALUE (<c>Ubel.cpp</c> <c>IsLikelyFloat</c>: "Float" only for a
    /// clean .0/.5 at or below 1000, "Float?" otherwise; the same for "Double"), while the row's
    /// Name (<c>?0x14_float</c>), Offset and Size stay put. Compared exactly, a stat draining from
    /// 100.0 to 87.3 would rebuild the grid -- and jump it to the top -- on every Auto tick where the
    /// label flips: the [LWREFRESH-2026-08-21] defect, with no layout change at all. The kind is
    /// already in the Name, and a guessed row is never editable or navigable, so the only cost is
    /// that a reused row keeps the first walk's label.</para>
    /// </remarks>
    private static bool HasSameRowLayout(IList<LiveFieldValue> shown, IList<LiveFieldValue> fresh, int shownCount)
    {
        if (shownCount == 0 || shownCount != fresh.Count) return false;
        for (int i = 0; i < shownCount; i++)
        {
            var a = shown[i];
            var b = fresh[i];
            if (a.IsGuessed != b.IsGuessed || a.FixedCount != b.FixedCount || a.Offset != b.Offset || a.Size != b.Size
                || !string.Equals(a.Name, b.Name, StringComparison.Ordinal))
                return false;
            var ta = a.IsGuessed ? a.TypeName.TrimEnd('?') : a.TypeName;
            var tb = b.IsGuessed ? b.TypeName.TrimEnd('?') : b.TypeName;
            if (!string.Equals(ta, tb, StringComparison.Ordinal))
                return false;
        }
        return true;
    }

    /// <summary>The type name of the RowMap row, which no reflected field has.</summary>
    private const string RowMapTypeName = "DataTableRows";

    /// <summary>The synthetic "RowMap" field a DataTable's grid carries: the row the user clicks to drill
    /// into its rows, and the row view's <see cref="BreadcrumbItem.ContainerField"/>. A row view's crumb holds
    /// this shape however the view was reached ([W4-BOOKMARK-DT], [WALK-REFRESH-SCALAR-SHRINK]), so whatever
    /// reads the crumb's field sees one shape.</summary>
    /// <remarks>[LW-CONTAINER-VIEW-CLASSNAME-ACTIONS] With <paramref name="tableAddr"/>, the row carries the RowMap's
    /// own address -- the table + RowMapOffset, its TSparseArray, where the DLL reads the rows -- as every instance row
    /// a walk renders carries its own: Copy Addr refuses a row without one, and Hex / +CE need it. Every caller passes
    /// the table's address, so the crumb's field has that one shape too.</remarks>
    internal static LiveFieldValue SyntheticRowMapField(DataTableWalkResult dtResult, string? tableAddr = null) => new()
    {
        Name = "RowMap",
        TypeName = RowMapTypeName,
        Offset = dtResult.RowMapOffset,
        FieldAddress = ParseHexAddr(tableAddr ?? "") is var table and not 0
            ? $"0x{table + (ulong)dtResult.RowMapOffset:X}" : "",
        Size = 0,
        // Badge here too: this row is what the user clicks to drill in, so the
        // "only 64 of these are actually fetched" fact belongs BEFORE the click,
        // not only after it.
        TypedValue = DataTableFieldPreview(dtResult),
        DataTableRowCount = dtResult.RowCount,
        DataTableStructName = dtResult.RowStructName,
        DataTableFNameSize = dtResult.FNameSize,
        DataTableStride = dtResult.Stride,
        DataTableRowStructAddr = dtResult.RowStructAddr,
        DataTableRowData = dtResult.Rows,
    };

    /// <summary>[CEXPORT-ENUMNAMES-NOTE] Every DataTable reading goes through here, so the enum-names
    /// latch it carries reaches the export notes -- a table's own walk can run before the row walk that trips
    /// detection.</summary>
    private async Task<DataTableWalkResult> ReadDataTableRowsAsync(
        string addr, int offset = 0, int limit = 64, CancellationToken ct = default)
    {
        var dt = await _dump.WalkDataTableRowsAsync(addr, offset, limit, ct);
        _enumNamesFailed |= dt.EnumNamesFailed;
        return dt;
    }

    /// <summary>
    /// Detect DataTable and inject a synthetic RowMap field for container navigation.
    /// Fire-and-forget, so the row fetch never blocks the UI.
    /// </summary>
    private async Task TryLoadDataTableRowsAsync(RowMapLoadStart start)
    {
        try
        {
            var dtResult = await ReadDataTableRowsAsync(start.DataTableAddr);

            // Inject a synthetic "RowMap" field at the end of the field list
            var syntheticField = SyntheticRowMapField(dtResult, start.DataTableAddr);

            // Apply on the UI thread, GUARDED: UpdateDisplay fires this
            // and forgets it. If the user navigated to another object during the
            // WalkDataTableRows round-trip, landing the synthetic RowMap (and
            // caching its rows) would attach the previous DataTable's data to the
            // CURRENT object's field grid — a stale-data glitch. Drop the result
            // when the displayed view changed under us. Both the check and the
            // mutation run on the UI thread so the view's state reads consistently
            // and _cachedDataTableRows is written race-free.
            await Dispatcher.UIThread.InvokeAsync(() =>
            {
                if (!RowMapLoadStillCurrent(start))
                {
                    _log.Info($"DataTable RowMap load superseded for {start.DataTableAddr} " +
                              $"(now {CurrentAddress}, bc {Breadcrumbs.Count}/{start.Depth}) — dropped");
                    return;
                }
                _cachedDataTableRows = dtResult;
                if (ShownRowMap() is { } shown) shown.CopyLiveValuesFrom(syntheticField);
                else Fields.Add(syntheticField);
            });
        }
        catch (Exception ex)
        {
            _log.Error($"Failed to load DataTable rows for {start.DataTableAddr}", ex);
            // The DLL answers so for a table that has emptied, too. The last reading's rows may be freed by now, and a
            // kept RowMap row would still open them.
            await Dispatcher.UIThread.InvokeAsync(() =>
            {
                if (!RowMapLoadStillCurrent(start)) return;
                _cachedDataTableRows = null;
                if (ShownRowMap() != null) Fields.RemoveAt(Fields.Count - 1);
            });
        }
    }

    /// <summary>The RowMap row at the end of a DataTable's grid, or null when there is none yet.</summary>
    private LiveFieldValue? ShownRowMap()
        => Fields.Count > 0 && Fields[^1] is { TypeName: RowMapTypeName } last ? last : null;

    /// <summary>What a RowMap row load was started on: the table, the spine's depth and the crumb on top.</summary>
    internal sealed record RowMapLoadStart(string DataTableAddr, int Depth, BreadcrumbItem? Crumb);

    /// <summary>The RowMap row load started last. Internal for tests: the load lands through a dispatcher hop no
    /// unit test runs, so a test asks <see cref="RowMapLoadStillCurrent"/> about this instead.</summary>
    internal RowMapLoadStart? LastRowMapLoad { get; private set; }

    /// <summary>Whether a RowMap row load may still land: the DataTable it was started on is still the view on
    /// screen -- on the trail AND in the grid.</summary>
    /// <remarks>[LW-BACK-CONTAINER-HEADER-ADDR] The crumb, by reference: the table's own RowMap row view carries the
    /// table's address too, and a spine restored by the Back out of a re-root can put it at the very depth the load
    /// started at. And the grid's stamp as well as the trail's top: Back pops the row view's crumb before the table's
    /// walk returns, so for that long the trail names the table while the grid still holds the row view's rows. Either
    /// way the load would append a RowMap row to the rows grid.</remarks>
    internal bool RowMapLoadStillCurrent(RowMapLoadStart start)
        => CurrentAddress == start.DataTableAddr && Breadcrumbs.Count == start.Depth
           && ReferenceEquals(CurrentCrumb, start.Crumb) && ReferenceEquals(_renderedCrumb, start.Crumb);

    /// <summary>
    /// [LW-BACK-CONTAINER-HEADER-ADDR] List <paramref name="classAddr"/>'s functions -- none when it is empty -- for a
    /// view rendered without a walk. Recording it as the class on screen is also what tells a list still loading for
    /// another class that it lost the race. Already the class on screen: its list is shown, or on its way.
    /// </summary>
    private void ShowFunctionsOf(string classAddr, string className)
    {
        if (string.Equals(_currentClassAddr, classAddr, StringComparison.Ordinal))
        {
            // The same class: its name only fills in -- a crumb that has its address but not its name keeps the one
            // the walk on screen gave.
            if (className.Length > 0) FunctionsClassName = className;
            return;
        }
        MarkFunctionsStale();
        _currentClassAddr = classAddr;
        FunctionsClassName = className;
        _pendingFunctionsLoad = LoadFunctionsAsync(classAddr);
    }

    /// <summary>True while the Functions rows are the previous class's (see <see cref="MarkFunctionsStale"/>).</summary>
    private bool _functionsStale;

    /// <summary>
    /// [LW-BACK-CONTAINER-HEADER-ADDR] The class on screen changed and its list is still loading. The rows stay:
    /// emptying them resizes the Functions section, and the field grid with it, under a scroll restore. But they are
    /// the previous class's while the header's address has already moved: PIPE would fire one there, and the DLL finds
    /// the function by NAME on that object's class, so a name the new class also has runs the new class's function with
    /// arguments laid out for the old one. So every row action refuses until the new list lands.
    /// </summary>
    private void MarkFunctionsStale() => _functionsStale = true;

    /// <summary>The refusal line a row action put up while the rows were stale, until the rows stop being stale.</summary>
    private string? _functionsRefusal;

    /// <summary>Refuse a Functions row action, and say so under its button's label, while the rows are stale.</summary>
    private bool RefusedWhileFunctionsLoad(string action)
    {
        if (!_functionsStale) return false;
        StatusText = _functionsRefusal = FunctionsLoadingText(action);
        _log.Info($"{action} refused: the Functions rows are the previous class's; {_currentClassAddr}'s list is still loading");
        return true;
    }

    /// <summary>The rows are the class on screen's again, or gone. A refusal line still showing says "still loading",
    /// which is no longer true, so it goes; any line put up since stays.</summary>
    private void EndFunctionsStale()
    {
        _functionsStale = false;
        if (_functionsRefusal is { } refusal && StatusText == refusal) StatusText = "";
        _functionsRefusal = null;
    }

    /// <summary>Empty the Functions list and hide its section: there is no class, or its list could not be read. The
    /// selection is detached first: it is bound to the grid being cleared.</summary>
    private void ClearFunctionList()
    {
        _allFunctions.Clear();
        SelectedFunction = null;
        Functions.Clear();
        HasFunctions = false;
        EndFunctionsStale();
    }

    private async Task LoadFunctionsAsync(string classAddr)
    {
        if (string.IsNullOrEmpty(classAddr) || classAddr == "0x0")
        {
            ClearFunctionList();
            return;
        }

        try
        {
            // [VND584-04] With the functions the class gets only through an interface: FIRE reaches them by name, so
            // they belong on the list it is fired from.
            var funcs = await _dump.WalkFunctionsWithInterfacesAsync(classAddr);
            // [LW-BACK-CONTAINER-HEADER-ADDR] Another class went on screen while this list loaded. Landing it would list
            // one class's functions under another class's object, which PIPE fires a row at (see MarkFunctionsStale).
            if (!string.Equals(_currentClassAddr, classAddr, StringComparison.Ordinal)) return;
            EndFunctionsStale();   // both branches below leave this class's rows on screen
            // Every walk -- each Refresh and Auto Refresh tick included -- re-reads the class's
            // functions. The same UFunctions keep their rows, so the Functions grid keeps its
            // place instead of jumping to the top on every tick [KEYWORD-BOX-VIEW-KEEP].
            if (funcs.Count > 0 && SameFunctions(_allFunctions, funcs))
            {
                HasFunctions = true;
                return;
            }
            _allFunctions.Clear();
            _allFunctions.AddRange(funcs);
            HasFunctions = funcs.Count > 0;
            ApplyFunctionFilter();
        }
        catch
        {
            if (!string.Equals(_currentClassAddr, classAddr, StringComparison.Ordinal)) return;   // the newer class's list stays
            ClearFunctionList();
        }
    }

    /// <summary>
    /// Rebuild the visible <see cref="Functions"/> collection from
    /// <see cref="_allFunctions"/> using <see cref="FunctionFilter"/>.
    /// Case-insensitive substring match on what the Name column shows. Empty
    /// filter shows everything. Mirrors the InterestingFunctions filter pattern
    /// so the UX is consistent across the two UFunction views.
    /// </summary>
    private void ApplyFunctionFilter()
    {
        // Space-separated terms are ANDed, each hitting any of the row's fields -- the
        // shared Object Tree filter semantics. Empty filter shows everything.
        var terms = ObjectTreeFilter.SplitTerms(FunctionFilter);
        var rows = terms.Length == 0
            ? new List<FunctionInfoModel>(_allFunctions)
            // [VND584-04] Field-level OR over what the Name column shows: the name and, for an interface's, the interface.
            : _allFunctions.Where(f => ObjectTreeFilter.MatchesAllTerms(terms, f.Name, f.ViaInterface)).ToList();
        // Detach before rebuilding the selection-bound grid; unchanged rows are not rebuilt.
        FunctionsView.Update(Functions, rows, () => SelectedFunction = null, FunctionFilter);
    }

    /// <summary>True when <paramref name="fresh"/> lists the same UFunctions, in order.</summary>
    private static bool SameFunctions(IReadOnlyList<FunctionInfoModel> shown, IReadOnlyList<FunctionInfoModel> fresh)
    {
        if (shown.Count != fresh.Count) return false;
        for (int i = 0; i < fresh.Count; i++)
        {
            if (!string.Equals(shown[i].Address, fresh[i].Address, StringComparison.Ordinal) ||
                !string.Equals(shown[i].Name, fresh[i].Name, StringComparison.Ordinal))
                return false;
        }
        return true;
    }

    /// <summary>
    /// Public entry point for cross-tab navigation: scroll to and select
    /// the named function in the Functions DataGrid. Returns true when the
    /// function was found and made current; false when the class has no
    /// such function (caller should still expand the section so the user
    /// can see the full list).
    /// </summary>
    public async Task<bool> TrySelectFunctionByNameAsync(string functionName)
    {
        if (string.IsNullOrEmpty(functionName)) return false;

        // Wait for any in-flight LoadFunctionsAsync triggered by the
        // preceding NavigateToAddress to finish. UpdateDisplay() kicks the
        // function load fire-and-forget so fields render immediately;
        // without this await the cross-tab navigator races the loader and
        // sees an empty _allFunctions on the first click after a class
        // change, and only a second click, after the load has completed,
        // would select the function.
        if (_pendingFunctionsLoad is { IsCompleted: false } pending)
        {
            try { await pending; }
            catch { /* loader logs its own error path; treat as miss */ }
        }

        if (_allFunctions.Count == 0) return false;

        // Clear filter first — a previously typed filter could hide the
        // target row even though it's in the underlying list. Flush before blanking:
        // this is a NAVIGATION clear, the case the keyword-search rule names.
        if (!string.IsNullOrEmpty(FunctionFilter))
        {
            _functionFilterMemory.Flush();
            FunctionsView.Forget();   // the program empties the box, not the user
            FunctionFilter = "";
        }

        // Auto-expand the section so the user can actually see the target
        // row without an extra click after a cross-tab navigation.
        IsFunctionsExpanded = true;

        foreach (var f in Functions)
        {
            if (string.Equals(f.Name, functionName, StringComparison.Ordinal))
            {
                SelectedFunction = f;
                ScrollToFunctionRequested?.Invoke(functionName);
                return true;
            }
        }
        return false;
    }
}

/// <summary>
/// A breadcrumb navigation item, recording navigation history for CE XML export.
/// </summary>
public sealed class BreadcrumbItem : ObservableObject
{
    public string Address { get; init; } = "";

    private string _label = "";
    /// <summary>The crumb's button text. Settable, and announced, because a container view's label carries the count
    /// and the truncation badge, and a Refresh inside the view re-derives both from what it read.
    /// [WALK-REFRESH-SCALAR-SHRINK]</summary>
    public string Label { get => _label; set => SetProperty(ref _label, value); }
    public string ClassAddr { get; init; } = "";

    /// <summary>Offset of the field that was clicked to reach this level (hex).</summary>
    public int FieldOffset { get; init; }

    /// <summary>Field name (e.g., "m_pAttributeSetHealth").</summary>
    public string FieldName { get; init; } = "";

    /// <summary>Class name of the object this breadcrumb resolves to (the pointer
    /// target / array element / struct type). Drives the +Type opt-in for a spine
    /// node that is NOT a container view (GameState, PawnPrivate, an array element
    /// [0]). Container-view nodes surface their element type via ContainerField
    /// instead. Empty when the class wasn't known at push time.</summary>
    public string TargetClassName { get; init; } = "";

    /// <summary>True if navigation was through a pointer dereference (ObjectProperty), false for inline struct.</summary>
    public bool IsPointerDeref { get; init; }

    /// <summary>[CEXML-HANDLE-HOP] This level was reached through a handle -- a weak / soft / lazy pointer or a
    /// delegate binding -- that the DLL resolved to <see cref="Address"/>. The slot at <see cref="FieldOffset"/>
    /// holds an object index and serial, not an address, so a CE chain cannot dereference it: every export
    /// re-roots here, as it does at a hop with no offset. <see cref="FieldOffset"/> stays the real field offset,
    /// which display and Back re-hydration key on.</summary>
    public bool IsHandleHop { get; init; }

    /// <summary>Field name the user was looking at before drilling in; Back scrolls back to it.</summary>
    public string? ScrollHintFieldName { get; set; }

    /// <summary>
    /// Rows that were SELECTED when the user last left this level (multi-select),
    /// replayed by Back / Forward / a breadcrumb jump. Stored as name+offset
    /// records rather than <see cref="LiveFieldValue"/> references: the forward
    /// stack can hold several levels at once and must not pin their field lists
    /// alive. Null when never captured — crumbs built by Locate-in-GWorld or a
    /// bookmark spine re-resolution; the restore ladder then uses the row drilled
    /// through (on Back / a jump) or <see cref="ScrollHintFieldName"/>.
    /// </summary>
    public List<BookmarkFieldRef>? ViewSelectedFields { get; set; }

    /// <summary>Topmost visible row when the user last left this level — the scroll
    /// anchor (the Avalonia DataGrid exposes no pixel-offset API, so the position is
    /// restored by scrolling this row back into view). Null when never captured, or
    /// when the grid had no realised rows.</summary>
    public BookmarkFieldRef? ViewTopRow { get; set; }

    /// <summary>True if this breadcrumb represents a container element view (Array/Map/Set/DataTable).</summary>
    public bool IsContainerView { get; init; }

    /// <summary>The source container field (for refreshing container views). Settable for the same reason as
    /// <see cref="Label"/>: what is read from the crumb later must be the latest reading of the container, not the
    /// drill's, so a re-read inside the view replaces it. [WALK-REFRESH-SCALAR-SHRINK]</summary>
    public LiveFieldValue? ContainerField { get; set; }

    /// <summary>[LW-BACK-CONTAINER-HEADER-ADDR] A container view's OWNER class: the class whose functions the view
    /// lists, while <see cref="Address"/> is the object they fire at. Taken at the drill, which comes from the owner's
    /// walk. Settable, because a crumb that never had one -- rebuilt from a bookmark file or a Locate path -- learns it
    /// from the next walk of its owner. Empty means unknown, and an unknown owner lists no functions: a DataTable row
    /// view restored from a bookmark file stays so, since only its rows are ever walked again. Never persisted: a
    /// class address dies with the game process.</summary>
    public string OwnerClassAddr { get; set; } = "";

    /// <summary>[LW-CONTAINER-VIEW-CLASSNAME-ACTIONS] That class's NAME, learned with <see cref="OwnerClassAddr"/>: what
    /// INV and AA(Baked) bake as the class to find an instance of, where the header names the container instead.</summary>
    public string OwnerClassName { get; set; } = "";

    /// <summary>[LW-CONTAINER-VIEW-CLASSNAME-ACTIONS] The owner's own name, as its view's header shows it, learned with
    /// <see cref="OwnerClassAddr"/>: what a reference scan from the container view (which scans the owner) is named.
    /// For an inline-struct owner that is its crumb's label; for an object, the object's name, not the label of the
    /// crumb before this one, which a Locate spine sets to an element index ("[0]").</summary>
    public string OwnerName { get; set; } = "";

    /// <summary>True if this breadcrumb represents a DataTable row container view.</summary>
    public bool IsDataTableView { get; init; }

    /// <summary>Cached DataTable walk result (for refreshing DataTable row views).</summary>
    public DataTableWalkResult? DataTableData { get; set; }
}

/// <summary>
/// A saved bookmark slot capturing LiveWalker navigation state.
/// </summary>
public sealed class BookmarkSlot : ObservableObject
{
    public int SlotIndex { get; init; }

    /// <summary>1-based display number for UI binding.</summary>
    public int DisplayNumber => SlotIndex + 1;

    private bool _isOccupied;
    public bool IsOccupied
    {
        get => _isOccupied;
        // TooltipText is computed from IsOccupied + the saved metadata. This refreshes it on a FLIP only; a re-save
        // into an occupied slot changes the metadata without one, so the save calls RefreshTooltip() [P8-BOOKMARK-TIP].
        set { if (SetProperty(ref _isOccupied, value)) OnPropertyChanged(nameof(TooltipText)); }
    }

    /// <summary>[P8-BOOKMARK-TIP] Re-announce <see cref="TooltipText"/> after the saved metadata changed in place.</summary>
    public void RefreshTooltip() => OnPropertyChanged(nameof(TooltipText));

    private string _label = "";
    public string Label { get => _label; set => SetProperty(ref _label, value); }

    /// <summary>
    /// Hover hint for the slot button. Always non-empty so the user can tell an
    /// empty slot from a filled one before clicking: empty slots explain how to
    /// save, occupied slots show the target and invite a jump-back.
    /// </summary>
    public string TooltipText => IsOccupied
        ? $"Jump to bookmark {DisplayNumber}: {SavedClassName} :: {SavedObjectName}\n{SavedAddress}\nClick to restore this view (object, selected rows, scroll)."
        : $"Bookmark {DisplayNumber}: empty - no bookmark saved.\nClick ★ then this slot to save the current view here.";

    // Saved navigation state
    public List<BreadcrumbItem> SavedBreadcrumbs { get; set; } = new();
    public string SavedAddress { get; set; } = "";
    public string SavedObjectName { get; set; } = "";
    public string SavedClassName { get; set; } = "";
    public string SavedClassAddr { get; set; } = "";
    public WorldWalkResult? SavedCachedWorld { get; set; }

    /// <summary>Field rows (name + byte offset) the user had selected at save time.</summary>
    public List<BookmarkFieldRef> SavedSelectedFields { get; set; } = new();

    /// <summary>
    /// Topmost visible field row at save time — the anchor the scroll position is
    /// restored from. Null when no row was visible (e.g. empty grid). The
    /// Avalonia DataGrid exposes no public pixel-offset scroll API, so the view
    /// position is restored by scrolling this row back into view.
    /// </summary>
    public BookmarkFieldRef? SavedTopRow { get; set; }
}

/// <summary>Identifies a field row for bookmark re-selection (name + byte offset).</summary>
public sealed record BookmarkFieldRef(string Name, int Offset);

/// <summary>
/// Mutable carrier letting a synchronous event handler hand a value back to the
/// raiser: it pulls the DataGrid's topmost-visible row from the View into the
/// ViewModel when a bookmark is saved (for scroll-position restore).
/// </summary>
public sealed class ViewAnchorRef { public BookmarkFieldRef? TopRow; }
