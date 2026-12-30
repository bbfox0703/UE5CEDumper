using System.Collections.ObjectModel;
using System.Globalization;
using System.Linq;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using UE5DumpUI.Core;
using UE5DumpUI.Helpers;
using UE5DumpUI.Models;
using UE5DumpUI.Services;

namespace UE5DumpUI.ViewModels;

/// <summary>One field of the pivot class, pickable as a projected value field
/// and annotated with key/value suitability scores.</summary>
public partial class PivotFieldPick : ObservableObject
{
    public PivotFieldInfo Info { get; }
    public double KeyScore  { get; }
    public int    ValueScore { get; }

    public PivotFieldPick(PivotFieldInfo info, double keyScore, int valueScore)
    {
        Info = info;
        KeyScore = keyScore;
        ValueScore = valueScore;
    }

    [ObservableProperty] private bool _isValue;

    /// <summary>Tick to add this field to the composite group key (Field mode). The
    /// group key becomes the TUPLE of the primary key field + every ticked key field.
    /// Inert in Identity / DataTable / Array modes (which have their own key).</summary>
    [ObservableProperty] private bool _isKey;

    public string Name          => Info.Name;
    /// <summary>[SNAPDIFF-SHADOWED-PROP] What the picker shows and the pivot names this field by -- the name, with the
    /// offset for one copy of a shadowed name. <see cref="Name"/> stays the property's own name, which the handoffs match
    /// with the offset that picks the copy ([PIVOT-HANDOFF-SHADOWED]).</summary>
    public string Label         => Info.Label;
    public string DeclaredType  => Info.DeclaredType;
    public int    DistinctCount => Info.DistinctCount;
    public int    InstanceCount => Info.InstanceCount;
    public string KeyScoreDisplay => KeyScore.ToString("0.00", CultureInfo.InvariantCulture);
}

/// <summary>One snapshot offered in the Suggest-Targets picker. Tick 2-4 of them —
/// ordered oldest → newest = Before … After — to define the change-discovery
/// sequence. With 3-4 the engine can tell a one-time event from per-frame noise.</summary>
public partial class DiscoverSnapshotPick : ObservableObject
{
    public SnapshotMeta Meta { get; }
    public long   Id      => Meta.Id;
    public string Display => Meta.PickerDisplay;
    public DiscoverSnapshotPick(SnapshotMeta meta) => Meta = meta;
    [ObservableProperty] private bool _isSelected;
}

/// <summary>
/// ViewModel for the experimental Class Pivot tab. Groups one class's captured
/// instances by intrinsic identity or a chosen key field and projects value
/// fields per group. Pure C# over the SQLite corpus — no DLL/pipe. A key-field
/// suggestion (reusing PropertyScoringTable + a type/name/cardinality scorer)
/// dissolves the "user must guess the business key" problem. See
/// docs/experimental-snapshot-spc-pivot.md §"Phase C".
/// </summary>
public partial class ClassPivotViewModel : ViewModelBase
{
    private readonly ISnapshotStore _store;
    private readonly ILoggingService _log;
    private readonly IPlatformService? _platform;
    private readonly IDumpService? _dump;
    private EngineState? _engineState;
    // [W1-PIVOT-SESSION] Live game session id (PeHash-CreationTime), kept exactly as Snapshot and SPC
    // keep theirs. A result row's ObjAddr is an address in the launch that captured it.
    private string _currentSessionId = "";
    // The launch the CURRENT results belong to ("" = none). Stamped when the results are set, not read
    // from SelectedSnapshot: a DataTable run walks the LIVE process whatever the snapshot picker shows,
    // and the picker can move after a run.
    private string _resultsSessionId = "";
    private readonly List<PivotClassInfo> _allClasses = new();
    /// <summary>Rows of the selected DataTable, cached so Run projects without a
    /// second pipe round-trip.</summary>
    private DataTableWalkResult? _dataTable;
    /// <summary>Rows requested per DataTable walk. A single page keeps the DataTable source simple;
    /// the status row reports when a table exceeds it.</summary>
    private const int DataTableRowLimit = 2000;
    // Monotonic guards so a stale (superseded) async load can't clobber the
    // collections after a newer snapshot/class selection. Rapidly switching the
    // class ComboBox would otherwise interleave two loads at the await boundary
    // and leave Fields holding a mix of two classes.
    private int _classLoadId;
    private int _fieldLoadId;
    // [PIVOT-ARRAY-LOADID] The array-field list's own counter. Sharing _classLoadId would let a class click in Array
    // source supersede the class-list load in flight and leave the previous snapshot's classes in the picker. A
    // source or snapshot switch bumps it too: the class it was loading for belongs to the list being replaced, and a
    // late result would auto-pick an array field whose prop load wipes the new source's Fields. Never the class load,
    // and never on a Refresh that keeps the snapshot: there the class can stay selected, and nothing would re-run it.
    private int _arrayFieldLoadId;
    private CancellationTokenSource? _pivotCts;   // heavy pivot run
    // [W1-PIVOT-LOADCTS] One CTS per list, not one shared: a field load must not cancel an in-flight CLASS load, which
    // nothing restarts, leaving the previous snapshot's classes in the picker.
    private CancellationTokenSource? _classLoadCts;   // class list loads (GROUP BY over ~1.7M rows)
    private CancellationTokenSource? _fieldLoadCts;   // field list loads
    // [A4-PIVOT-CROSSGAME-ID] The game (PeHash) whose snapshot list is on screen. Snapshot ids are per-game-DB
    // AUTOINCREMENT, so an id only names "the same snapshot" within one game.
    private string? _listedPe;
    private string CurrentPe => _engineState?.PeHash ?? "";

    [ObservableProperty] private string _selectedSource = "Snapshot";
    [ObservableProperty] private SnapshotMeta? _selectedSnapshot;
    [ObservableProperty] private string _classFilter = "";
    [ObservableProperty] private PivotClassInfo? _selectedClass;
    [ObservableProperty] private DataTablePick? _selectedDataTable;
    [ObservableProperty] private PivotArrayFieldInfo? _selectedArrayField;
    [ObservableProperty] private string _selectedKeyMode = "Identity (object path)";
    [ObservableProperty] private string? _selectedKeyField;
    [ObservableProperty] private bool   _isBusy;
    [ObservableProperty] private string _statusText = "";
    [ObservableProperty] private PivotResultRow? _selectedResult;
    /// <summary>Client-side substring filter over the results grid (key + values).</summary>
    [ObservableProperty] private string _resultFilter = "";

    // --- Change-driven discovery: the automatic front-door. Instead of making
    // the user guess which class/key to pivot when the target is unknown, find the
    // (class, prop) targets whose value MOVED between two snapshots (capture
    // before/after an in-game action), ranked by "looks like game state". The user
    // picks from a short list; "Use →" fills the pivot below and runs it. Pure C#
    // over the SQLite corpus (reuses the SPC intersection load). See
    // docs/experimental-snapshot-spc-pivot.md §"Phase C — C3".
    [ObservableProperty] private bool   _isDiscovering;
    [ObservableProperty] private string _discoverStatus = "";
    [ObservableProperty] private DiscoveryCandidate? _selectedDiscoverResult;
    /// <summary>The newest selected snapshot — the one the pivot targets on "Use →"
    /// (its values + addresses are current).</summary>
    private long? _discoverNewestId;   // by id: every refresh of the list makes new instances
    private CancellationTokenSource? _discoverCts;

    public ObservableCollection<DiscoveryCandidate> DiscoverResults { get; } = new();

    /// <summary>The snapshots offered to the discovery picker (newest first). Tick
    /// 2-4 to define the Before … After sequence.</summary>
    public ObservableCollection<DiscoverSnapshotPick> DiscoverPicks { get; } = new();

    /// <summary>Discovery needs 2-4 distinct snapshots (Before … After). With 3-4 it
    /// can separate a one-time event from per-frame noise (the shape ranking).</summary>
    public bool CanDiscover => !IsDiscovering && !IsBusy
        && SelectedDiscoverCount is >= 2 and <= 4;

    /// <summary>How many snapshots the user has ticked in the discovery picker.</summary>
    public int SelectedDiscoverCount => DiscoverPicks.Count(p => p.IsSelected);

    /// <summary>Live hint under the picker reflecting the current selection count.</summary>
    public string DiscoverHint => SelectedDiscoverCount < 2
        ? "Pick at least 2 snapshots (Before … After)."
        : SelectedDiscoverCount > 4
            ? "Pick at most 4 snapshots."
            : $"{SelectedDiscoverCount} snapshots selected.";

    /// <summary>Pivot data source: persisted snapshots (scalar), persisted
    /// snapshot struct-arrays (inner-key pivot), or a live DataTable
    /// (zero-config — RowName is the key). DataTable mode needs a live connection.</summary>
    public IReadOnlyList<string> SourceOptions { get; } =
        new[] { "Snapshot", "Snapshot Array", "DataTable" };

    public IReadOnlyList<string> KeyModeOptions { get; } =
        new[] { "Identity (object path)", "Field" };

    public ObservableCollection<SnapshotMeta> Snapshots { get; } = new();
    public ObservableCollection<PivotClassInfo> Classes { get; } = new();
    public ObservableCollection<DataTablePick> DataTables { get; } = new();
    public ObservableCollection<PivotArrayFieldInfo> ArrayFields { get; } = new();
    public ObservableCollection<PivotFieldPick> Fields { get; } = new();
    public ObservableCollection<string> KeyFieldOptions { get; } = new();
    public ObservableCollection<PivotResultRow> Results { get; } = new();

    /// <summary>Raised to open a pivot group's representative object in Live Walker.</summary>
    public event Action<string>? NavigateToInstance;

    /// <summary>Locate the selected group's representative object within the GWorld
    /// graph (shortest pointer path GWorld → object, shown in Live Walker).</summary>
    public event Action<string>? LocateInGWorld;
    /// <summary>Engine-rooted counterpart (path rooted at the live UGameEngine) —
    /// reaches engine-layer objects the GWorld graph can't.</summary>
    public event Action<string>? LocateInGameEngine;

    /// <summary>[W1-PIVOT-SESSION] A result row is selected AND the results belong to the CURRENT live
    /// session, so the row's ObjAddr is still an address in the running game. Gates every row handoff,
    /// as Snapshot Diff and SPC gate theirs.
    /// Without it, right after a reconnect the DEFAULT snapshot is a previous launch's, and the handoffs
    /// would give the running game a dead process's address.</summary>
    public bool CanUseResultRowActions =>
        SelectedResult != null
        && !string.IsNullOrEmpty(_currentSessionId)
        && _resultsSessionId == _currentSessionId;
    /// <summary>[UI-TEXT-AUDIT-2026-11-18] Open in Live Walker and the Locates walk the row's ObjAddr as a UObject:
    /// <see cref="CanUseResultRowActions"/>, and the row is not a DataTable row, whose address is struct data.</summary>
    public bool CanOpenResultObject => CanUseResultRowActions && SelectedResult is { IsDataTableRow: false };
    /// <summary>The selected row can be located: <see cref="CanOpenResultObject"/>.</summary>
    public bool CanLocateResult => CanOpenResultObject;
    /// <summary>Same precondition as <see cref="CanLocateResult"/>. NOT gated on the client
    /// IsGWorldAvailable flag: the DLL is the source of truth for GWorld, and a stale/false
    /// flag would disable this button on games where GWorld IS resolved.</summary>
    public bool CanLocateResultInGWorld => CanOpenResultObject;

    /// <summary>[AOBMAKER-EVAL-2026-09-29] The shared AOBMaker availability the HEX button reads. Never null:
    /// without a bridge it simply stays unavailable.</summary>
    public AobMakerStatus AobMaker { get; }

    /// <summary>[AOBM-OBJECT-HEX] The HEX button: the same [W1-PIVOT-SESSION] gate as the other row handoffs, and a
    /// reachable plugin.</summary>
    public bool CanHexResult => CanUseResultRowActions && AobMaker.IsAvailable;

    partial void OnSelectedResultChanged(PivotResultRow? value) => RaiseResultRowActionGates();

    private void RaiseResultRowActionGates()
    {
        OnPropertyChanged(nameof(CanUseResultRowActions));
        OnPropertyChanged(nameof(CanOpenResultObject));
        OnPropertyChanged(nameof(CanLocateResult));
        OnPropertyChanged(nameof(CanLocateResultInGWorld));
        OnPropertyChanged(nameof(CanHexResult));
    }
    partial void OnResultFilterChanged(string value)
    {
        ApplyResultFilter();
        _resultFilterMemory.Schedule(value);
    }

    public bool IsSnapshotSource  => SelectedSource == "Snapshot";
    public bool IsArraySource     => SelectedSource == "Snapshot Array";
    public bool IsDataTableSource => SelectedSource == "DataTable";
    /// <summary>Both snapshot modes pick from the same snapshot + class pickers.</summary>
    public bool UsesSnapshot      => IsSnapshotSource || IsArraySource;
    public bool IsFieldKeyMode    => SelectedKeyMode == "Field";
    /// <summary>The key-field picker is only meaningful for scalar snapshot Field
    /// mode; Array keys on the inner-key value, DataTable on RowName.</summary>
    public bool ShowKeyField => IsSnapshotSource && IsFieldKeyMode;

    public bool CanRunPivot => !IsBusy && (
        IsDataTableSource ? (SelectedDataTable != null && _dataTable != null) :
        IsArraySource     ? (SelectedSnapshot != null && SelectedClass != null && SelectedArrayField != null) :
        (SelectedSnapshot != null && SelectedClass != null
            && (!IsFieldKeyMode || !string.IsNullOrEmpty(SelectedKeyField))));

    /// <summary>The most recently started class/field load, started by a
    /// snapshot/class selection change. Exposed so tests can await the
    /// fire-and-forget chain deterministically; the live UI ignores it.</summary>
    public Task? PendingLoad { get; private set; }

    /// <summary>The snapshot-list refresh <see cref="SetEngineState"/> kicked off. A test seam only,
    /// exactly as in SnapshotViewModel: a test that awaited a SECOND refresh instead ran two rebuilds
    /// of the same collection concurrently.</summary>
    public Task? PendingRefresh { get; private set; }

    /// <summary>Per-session remembered class-filter keywords (LRU) surfaced as the
    /// class-filter box's AutoCompleteBox suggestions — see <see cref="KeywordSearchMemory"/>.</summary>
    private readonly KeywordSearchMemory _classFilterMemory;
    public ObservableCollection<string> ClassFilterHistory => _classFilterMemory.History;

    /// <summary>Per-session remembered result-filter keywords (LRU) surfaced as the
    /// results-grid filter box's AutoCompleteBox suggestions.</summary>
    private readonly KeywordSearchMemory _resultFilterMemory;
    public ObservableCollection<string> ResultFilterHistory => _resultFilterMemory.History;

    public ClassPivotViewModel(ISnapshotStore store, ILoggingService log,
                               IPlatformService? platform = null, IDumpService? dump = null,
                               AobMakerStatus? aobMaker = null)
    {
        _store = store;
        _log = log;
        _platform = platform;
        _dump = dump;
        AobMaker = aobMaker ?? new AobMakerStatus(null);
        AobMaker.PropertyChanged += (_, e) =>
        {
            if (e.PropertyName == nameof(AobMakerStatus.IsAvailable)) OnPropertyChanged(nameof(CanHexResult));
        };
        _classFilterMemory  = new KeywordSearchMemory(() => (ClassFilter, Classes.Count > 0));
        _resultFilterMemory = new KeywordSearchMemory(() => (ResultFilter, Results.Count > 0));
    }

    /// <summary>[CLASSPIVOT-DT-STARTUP-LOG] A game is connected: between <see cref="SetEngineState"/> and
    /// <see cref="ClearOnDisconnect"/>. The window restores the last source before any connection, and the DataTable
    /// list asked for then fails over a pipe that is not there; the connect lists it instead.</summary>
    private bool _connected;

    public void SetEngineState(EngineState state)
    {
        _engineState = state;
        _connected = true;
        _currentSessionId = state.GameSessionId;   // PeHash-CreationTime; matches capture-time GameSessionId
        RaiseResultRowActionGates();
        _store.SetActiveGame(state.PeHash);
        LoadDenylistFromStore();
        // A new connection invalidates any DataTable list/rows from a prior game.
        DataTables.Clear();
        _dataTable = null;
        SelectedDataTable = null;
        PendingRefresh = RefreshAsync();
        if (IsDataTableSource) PendingLoad = RefreshDataTablesAsync();
    }

    /// <summary>Drop the live DataTable pick (process-scoped, from FindInstances) and
    /// cancel pending work on disconnect. Snapshot-derived rows are
    /// disk-backed and PRESERVED — a reconnect re-populates via SetEngineState.</summary>
    public void ClearOnDisconnect()
    {
        _connected = false;
        CancelPendingWork();
        DataTables.Clear();
        _dataTable = null;
        SelectedDataTable = null;   // handler early-returns on null (no pipe call)
        // [W1-PIVOT-SESSION] No live session: the row handoffs close until the next connect.
        _currentSessionId = "";
        RaiseResultRowActionGates();
    }

    // --- Pivot-scope class denylist (right-click "Hide this class") ---
    // Independent from the SPC / Diff lists — hiding a class here only affects
    // the Pivot class picker.
    private HashSet<string> _excludedClasses = new(StringComparer.Ordinal);

    /// <summary>Classes the user hid from the Pivot picker (display + remove).</summary>
    public ObservableCollection<string> ActiveDenylist { get; } = new();

    /// <summary>True when at least one class is hidden — drives the chips bar's
    /// visibility (Avalonia won't bind an int Count to a bool IsVisible).</summary>
    public bool HasHiddenClasses => ActiveDenylist.Count > 0;

    private void LoadDenylistFromStore()
    {
        _excludedClasses = _store.GetClassDenylist(DenylistScope.Pivot);
        ActiveDenylist.Clear();
        foreach (var c in _excludedClasses.OrderBy(s => s, StringComparer.Ordinal))
            ActiveDenylist.Add(c);
        OnPropertyChanged(nameof(HasHiddenClasses));
    }

    /// <summary>Right-click "Hide this class" → add to the Pivot denylist and
    /// drop it from the picker. Operates on the right-clicked row (or the
    /// selected class as a fallback).</summary>
    [RelayCommand]
    private async Task HideClassAsync(PivotClassInfo? cls)
    {
        var name = cls?.ClassName ?? SelectedClass?.ClassName;
        if (string.IsNullOrEmpty(name) || _excludedClasses.Contains(name)) return;
        var updated = new HashSet<string>(_excludedClasses, StringComparer.Ordinal) { name };
        _store.SetClassDenylist(DenylistScope.Pivot, updated);
        LoadDenylistFromStore();
        if (ReferenceEquals(SelectedClass, cls)) SelectedClass = null;
        await LoadClassesAsync();   // refresh the dropdown without the hidden class
    }

    /// <summary>Remove one class from the Pivot denylist (chip click) → it
    /// reappears in the picker.</summary>
    [RelayCommand]
    private async Task RemoveFromDenylistAsync(string? className)
    {
        if (string.IsNullOrEmpty(className) || !_excludedClasses.Contains(className)) return;
        var updated = new HashSet<string>(_excludedClasses, StringComparer.Ordinal);
        updated.Remove(className);
        _store.SetClassDenylist(DenylistScope.Pivot, updated);
        LoadDenylistFromStore();
        await LoadClassesAsync();
    }

    /// <summary>Drop every class from the Pivot denylist.</summary>
    [RelayCommand]
    private async Task ClearDenylistAsync()
    {
        if (_excludedClasses.Count == 0) return;
        _store.SetClassDenylist(DenylistScope.Pivot, new HashSet<string>(StringComparer.Ordinal));
        LoadDenylistFromStore();
        await LoadClassesAsync();
    }

    partial void OnIsBusyChanged(bool value)
    {
        OnPropertyChanged(nameof(CanRunPivot));
        OnPropertyChanged(nameof(CanDiscover));
    }
    partial void OnIsDiscoveringChanged(bool value)         => OnPropertyChanged(nameof(CanDiscover));
    partial void OnSelectedSnapshotChanged(SnapshotMeta? value)
    {
        // While RefreshAsync rebuilds the Snapshots collection, the detach
        // (SelectedSnapshot=null) and the final re-selection must NOT re-enter the
        // class load — that runs Classes.Clear() inside the Snapshots Clear/Add and
        // trips Avalonia's "Source collection was modified during selection update".
        // RefreshAsync triggers the load itself once the rebuild has settled.
        if (_refreshing) return;
        _arrayFieldLoadId++;   // [PIVOT-ARRAY-LOADID] the old snapshot's array fields must not land under this one
        PendingLoad = LoadClassesAsync();
    }
    partial void OnSelectedKeyFieldChanged(string? value) => OnPropertyChanged(nameof(CanRunPivot));
    partial void OnSelectedDataTableChanged(DataTablePick? value)
    {
        if (IsDataTableSource)
        {
            PendingLoad = LoadDataTableFieldsAsync();
            return;
        }
        // The field list on screen is a snapshot class's: only what was read of the table goes. Coming back to the
        // DataTable source reads the picked one again.
        _dataTable = null;
        OnPropertyChanged(nameof(CanRunPivot));
    }
    partial void OnSelectedArrayFieldChanged(PivotArrayFieldInfo? value)
    {
        OnPropertyChanged(nameof(CanRunPivot));
        PendingLoad = LoadArrayPropsAsync();
    }

    partial void OnSelectedSourceChanged(string value)
    {
        OnPropertyChanged(nameof(IsSnapshotSource));
        OnPropertyChanged(nameof(IsArraySource));
        OnPropertyChanged(nameof(IsDataTableSource));
        OnPropertyChanged(nameof(UsesSnapshot));
        OnPropertyChanged(nameof(ShowKeyField));
        OnPropertyChanged(nameof(CanRunPivot));
        // Switching source clears the cross-source picker/result state so a stale
        // field list or row can't be Run against the wrong source. Detach bound
        // selections before clearing (Avalonia selection-model safety).
        _arrayFieldLoadId++;   // [PIVOT-ARRAY-LOADID] a late array-field list would refill what this clears
        _fieldLoadId++;        // ...and so would a late scalar or DataTable field list; not cancelled, so it still caches
        SelectedKeyField = null;
        SelectedArrayField = null;
        SelectedResult = null;
        Fields.Clear();
        KeyFieldOptions.Clear();
        ArrayFields.Clear();
        ClearResults();
        StatusText = "";
        if (IsDataTableSource)
        {
            if (SelectedDataTable != null) PendingLoad = LoadDataTableFieldsAsync();   // still picked, its fields cleared above
            else if (DataTables.Count == 0 && _connected) PendingLoad = RefreshDataTablesAsync();
        }
        else
        {
            // Snapshot vs Snapshot-Array have different class lists (array classes
            // are a subset) — reload for the new source.
            PendingLoad = LoadClassesThenKeptFieldsAsync();
        }
    }

    /// <summary>Load the source's classes, then the fields of the class that stayed picked. The switch cleared its
    /// fields, and a class list equal to the one on screen is not rebuilt, so no selection change asks for them.
    /// </summary>
    private async Task LoadClassesThenKeptFieldsAsync()
    {
        var kept = SelectedClass;
        int load = _classLoadId + 1;      // the load started on the next line
        await LoadClassesAsync();
        if (load != _classLoadId || kept == null || !ReferenceEquals(kept, SelectedClass)) return;
        if (IsDataTableSource) return;    // the source moved on meanwhile
        await (IsArraySource ? LoadArrayFieldsAsync() : LoadFieldsAsync());
    }

    partial void OnSelectedKeyModeChanged(string value)
    {
        OnPropertyChanged(nameof(IsFieldKeyMode));
        OnPropertyChanged(nameof(ShowKeyField));
        OnPropertyChanged(nameof(CanRunPivot));
    }

    partial void OnSelectedClassChanged(PivotClassInfo? value)
    {
        OnPropertyChanged(nameof(CanRunPivot));
        // Under the DataTable source the field list is the table's: a class reload landing there changes the class
        // behind it, and leaving that source loads the class's own fields. [CLASSPIVOT-DT-CONNECT-RACE]
        if (IsDataTableSource) return;
        PendingLoad = IsArraySource ? LoadArrayFieldsAsync() : LoadFieldsAsync();
    }

    partial void OnClassFilterChanged(string value)
    {
        ApplyClassFilter();
        _classFilterMemory.Schedule(value);
    }

    /// <summary>Right-click handoff target: switch to scalar Snapshot source,
    /// select <paramref name="className"/> in the newest snapshot, and surface
    /// <paramref name="propName"/> (ticked as a value field unless it became the
    /// auto-suggested key). No-op with a hint if no snapshot or class match. The
    /// caller (MainWindowViewModel) has already switched to the Class Pivot tab.
    /// <paramref name="propOffset"/> is the property's offset in the instance, -1 when the source has none.</summary>
    public async Task PivotForAsync(string className, string? propName, int propOffset = -1)
    {
        try
        {
            ClearError();
            SelectedSource = "Snapshot";
            if (Snapshots.Count == 0)
                await RefreshAsync();             // loads snapshots -> newest -> classes
            var pending = PendingLoad;            // class load kicked off by the above
            if (pending != null) { try { await pending; } catch { /* surfaced via SetError */ } }

            if (SelectedSnapshot == null)
            {
                // Not when the list could not be read: the error says so, and there may well be snapshots.
                StatusText = ErrorMessage == null
                    ? "No snapshot captured yet — capture one on the Snapshot tab first." : "";
                return;
            }

            if (!await SelectClassAndTickPropAsync(className, propName, propOffset))
            {
                // A class whose captured objects hold ONLY struct arrays has no scalar row, so it is missing from
                // the class list -- and the helper's "not in the selected snapshot" is false for it. Its arrays
                // pivot under the Snapshot Array source.
                var onlyArrays = await Task.Run(() => _store.ListPivotArrayFieldsAsync(SelectedSnapshot!.Id, className));
                if (onlyArrays.Count > 0)
                    StatusText = ArraysOnlyStatus(className, propName, onlyArrays.Select(a => a.ArrayField).ToList());
                return;
            }
            if (!string.IsNullOrEmpty(propName))
            {
                // [W1-DISCOVER-ARRAY] The helper ticks nothing for a prop that is not a captured numeric field --
                // right-click hands off any field -- and "Ready" would then read like the handoff had worked.
                // (A prop that IS the key field exists but is not ticked: still Ready.)
                if (HandedOffField(propName, propOffset) is { } handed)
                    StatusText = $"Ready: {className} · {handed.Label} — press Run Pivot.";
                else
                {
                    // A captured STRUCT ARRAY is pivotable too, under the Snapshot Array source -- the scalar
                    // field list just never shows it. Value Search hands off a struct-array inner value by its
                    // display name ("Cargo[3].Quantity"), which names its array before the '['.
                    var arrays = await Task.Run(() => _store.ListPivotArrayFieldsAsync(SelectedSnapshot!.Id, className));
                    var arrayName = ArrayFieldOf(propName, arrays.Select(a => a.ArrayField).ToList());
                    var what = ArrayWords(propName, arrayName);
                    StatusText = arrays.Any(a => a.ArrayField == arrayName)
                        ? $"'{propName}' is {what} of {className}: pivot it under the Snapshot Array source "
                          + $"({className} → {arrayName})."
                        : $"'{propName}' is not a pivotable field of {className} in this snapshot "
                          + "— only captured numeric fields and struct arrays can be pivoted.";
                }
            }
        }
        catch (Exception ex)
        {
            _log.Error(Constants.LogCatView, $"Pivot: handoff for {className}.{propName} failed", ex);
            SetError(ex);
        }
    }

    /// <summary>The struct-array field a handoff prop belongs to: "Cargo" for "Cargo", "Cargo[3].Quantity" or
    /// "Cargo[].Quantity" -- Value Search names an array element's inner value that way.</summary>
    internal static string ArrayFieldOf(string propName, IReadOnlyList<string> captured)
    {
        // A fixed array of arrays is captured as one array for each of its values ("Bags[1]"), so what is before the
        // first '[' is not always the array's name. A source that names the property alone means the first value's.
        if (captured.Where(a => propName == a || propName.StartsWith(a + "[", StringComparison.Ordinal))
                    .MaxBy(a => a.Length) is { } whole) return whole;
        if (captured.Contains(propName + "[0]")) return propName + "[0]";
        int i = propName.IndexOf('[');
        return i > 0 ? propName[..i] : propName;
    }

    private static string ArrayWords(string propName, string arrayName) =>
        arrayName == propName ? "a struct array"
        : FixedArrays.JoinName(arrayName) == FixedArrays.JoinName(propName) ? "captured as the struct array " + arrayName
        : "an element of the struct array " + arrayName;

    /// <summary>The hint for a class whose captured objects hold ONLY struct arrays (<paramref name="arrays"/>, by
    /// name). It reads the prop the way the class-found branch does: an array or its element points at that array
    /// ("Cargo[3].Quantity" at "Cargo"), and a prop that is no array at all is told it is not pivotable.</summary>
    internal static string ArraysOnlyStatus(string className, string? propName, IReadOnlyList<string> arrays)
    {
        if (string.IsNullOrEmpty(propName))
            return $"{className} has only struct arrays in this snapshot: pivot them under the "
                   + $"Snapshot Array source ({className} → {arrays[0]}).";
        var arrayName = ArrayFieldOf(propName, arrays);
        if (arrays.Contains(arrayName))
        {
            var what = ArrayWords(propName, arrayName);
            return $"'{propName}' is {what} of {className}, which has only struct arrays in this snapshot: pivot it "
                   + $"under the Snapshot Array source ({className} → {arrayName}).";
        }
        return $"'{propName}' is not a pivotable field of {className} in this snapshot — it has only struct arrays, "
               + $"which pivot under the Snapshot Array source ({className} → {arrays[0]}).";
    }

    /// <summary>Select <paramref name="className"/> in the CURRENTLY selected
    /// snapshot and tick <paramref name="propName"/> as a value field. Assumes the
    /// snapshot + class list are already loaded; awaits the field load it triggers.
    /// Returns false (with a status hint) when the class isn't in the snapshot.
    /// Shared by the right-click handoff (<see cref="PivotForAsync"/>) and the
    /// change-driven discovery "Use →" (<see cref="UseDiscoverCandidateAsync"/>).</summary>
    private async Task<bool> SelectClassAndTickPropAsync(string className, string? propName, int propOffset)
    {
        // Clear any active class filter so the target class is visible in the picker, then
        // match against the FULL list (_allClasses) — Classes itself is now the filtered
        // view, which might not contain the handoff target.
        // Flush before blanking: this is the navigation case CLAUDE.md's keyword-search
        // rule names explicitly, and a cross-tab handoff arriving right after the user
        // typed a class keyword is exactly when the debounce is still pending.
        if (!string.IsNullOrEmpty(ClassFilter))
        {
            _classFilterMemory.Flush();
            ClassFilter = "";   // OnClassFilterChanged → rebuilds Classes to the full set
        }
        var match = _allClasses.FirstOrDefault(c => c.ClassName == className);
        if (match == null)
        {
            StatusText = $"'{className}' is not in the selected snapshot — capture it, then retry.";
            return false;
        }

        if (ReferenceEquals(SelectedClass, match))
            PendingLoad = LoadFieldsAsync();  // already selected → no change event; reload explicitly
        else
            SelectedClass = match;            // triggers the field load
        var pending = PendingLoad;
        if (pending != null) { try { await pending; } catch { /* surfaced via SetError */ } }

        // [W1-DISCOVER-ARRAY] Only in FIELD mode is the key pick the grouping key. In Identity mode it groups
        // nothing, so skipping it there would leave the handed-off prop out of the pivot under a "Ready" status.
        // The key pick holds a label, so a shadowed copy is compared as one.
        var pick = HandedOffField(propName, propOffset);
        if (pick != null && !(IsFieldKeyMode && SelectedKeyField == pick.Label))
            pick.IsValue = true;
        return true;
    }

    /// <summary>
    /// [PIVOT-HANDOFF-SHADOWED] The field a handoff names: the copy of <paramref name="propName"/> at
    /// <paramref name="propOffset"/> when the class carries one there, else the first field of that name. A class can
    /// shadow a property name ([SNAPDIFF-SHADOWED-PROP]) and the picker lists each copy apart, so the name alone would
    /// tick the first copy whichever one the user picked. The name still decides: an offset that matches no copy (a
    /// source with none, -1, or one measured from another base) falls back to it.
    /// </summary>
    private PivotFieldPick? HandedOffField(string? propName, int propOffset)
    {
        if (string.IsNullOrEmpty(propName)) return null;
        // A property search names a fixed array once, and so did the snapshots of an older DLL: its first value.
        var joined = FixedArrays.JoinName(propName);
        bool Same(PivotFieldPick f) => FixedArrays.JoinName(f.Name) == joined;
        return (propOffset >= 0 ? Fields.FirstOrDefault(f => f.Info.Offset == propOffset && Same(f)) : null)
               ?? Fields.FirstOrDefault(f => f.Name == propName)
               ?? Fields.FirstOrDefault(Same);
    }

    // Re-entrancy guard for the Snapshots rebuild: coalesces overlapping refreshes and
    // suppresses the selection-triggered class load while the collection is mutating
    // (see OnSelectedSnapshotChanged). Without it, a recapture-then-open sequence hits
    // Avalonia's "Source collection was modified during selection update" — RefreshAsync
    // then throws, the snapshot list silently fails to update, and the user sees stale
    // ("old data") snapshots.
    private bool _refreshing;

    /// <summary>The message a failed list read put up, so the next read that works takes down that one and no other.</summary>
    private string? _listError;

    [RelayCommand]
    public async Task RefreshAsync()
    {
        if (_refreshing) return;   // coalesce overlapping refreshes (rapid tab re-entry / clicks)
        var pe = CurrentPe;        // [A4-PIVOT-CROSSGAME-ID] the game this list is read from
        // Off the UI thread: Microsoft.Data.Sqlite "*Async" runs synchronously on the
        // caller, so awaiting it on the UI thread would block + run the collection
        // rebuild inline inside a binding event (the crash).
        // Exclude UNUSABLE snapshots (captures that spanned a GObjects drift): a
        // pivot over temporally-inconsistent rows mixes two worlds' instances.
        List<SnapshotMeta> list;
        try
        {
            list = (await Task.Run(() => _store.ListSnapshotsAsync()))
                .Where(m => m.IsUsable).ToList();
            if (_listError != null && ErrorMessage == _listError) ClearError();
            _listError = null;
        }
        catch (Exception ex)
        {
            _log.Error(Constants.LogCatView, "Pivot: list snapshots failed", ex);
            SetError(ex);
            _listError = ErrorMessage;
            // The same game: the list on screen is still its own. Another game: those ids name other snapshots in its
            // database, so the picker is emptied.
            if (pe == _listedPe) return;
            list = new List<SnapshotMeta>();
        }

        // Capture what the user had chosen BEFORE the rebuild throws the objects
        // away, or a refresh resets the picker to "newest" plus the two-newest ticks and
        // silently discards a deliberate choice. SnapshotMeta is a class and
        // UiCollection.Reset repopulates with NEW instances, so this must round-trip by
        // Id — never by reference or index.
        //
        // [A4-PIVOT-CROSSGAME-ID] ...but only within ONE game: after a reconnect to a different game the same Id names
        // some other snapshot. SetEngineState also runs on a same-game Extra Scan, which must keep the pick, so
        // the test is "did the game change", not "was there a connect".
        bool sameGame = pe == _listedPe;
        if (!sameGame) ClearDiscovered();   // its targets name snapshots of the other game's database
        long? keepSnapshotId = sameGame ? SelectedSnapshot?.Id : null;
        var keepTicked = sameGame
            ? DiscoverPicks.Where(p => p.IsSelected).Select(p => p.Id).ToHashSet()
            : new HashSet<long>();

        _refreshing = true;
        try
        {
            // Rebuild with the selection-triggered class load SUPPRESSED (the detach +
            // re-select must not run Classes.Clear() during the Snapshots Clear/Add).
            UiCollection.Reset(Snapshots, list, () => SelectedSnapshot = null);
            // Drop cache entries for snapshots that no longer exist (deleted) so a
            // recaptured Id can't ever read a stale class/field list.
            var liveIds = new HashSet<long>(list.Select(s => s.Id));
            // [A4-PIVOT-CROSSGAME-ID] Scoped to THIS game: another game's entries are keyed apart and stay valid.
            foreach (var k in _classCache.Keys.Where(k => k.Item1 == pe && !liveIds.Contains(k.Item2)).ToList())
                _classCache.Remove(k);
            foreach (var k in _fieldCache.Keys.Where(k => k.Item1 == pe && !liveIds.Contains(k.Item2)).ToList())
                _fieldCache.Remove(k);
            // Restore the previous selection, falling back to the newest. A snapshot
            // that was deleted between refreshes simply isn't in `list`, so the
            // FirstOrDefault misses and the fallback takes over — and the cache prune
            // just above has already dropped its entries.
            SelectedSnapshot =
                (keepSnapshotId is long id ? Snapshots.FirstOrDefault(m => m.Id == id) : null)
                ?? (Snapshots.Count > 0 ? Snapshots[0] : null);
            // Rebuild the discovery picker, keeping whatever was ticked. Only a first
            // build (nothing ticked yet) falls back to the two newest — the common
            // "capture before/after an action" flow.
            RebuildDiscoverPicks(keepTicked);
            _listedPe = pe;
        }
        catch (Exception ex)
        {
            _log.Error(Constants.LogCatView, "Pivot: list snapshots failed", ex);
            SetError(ex);
        }
        finally
        {
            _refreshing = false;
        }
        // Now that the collection rebuild has settled and suppression is lifted, load
        // classes for the final selection once — no re-entrancy into the selection model.
        // No selection clears them: the classes on screen are then another game's. Not under the DataTable source, which
        // shows its own fields in the same list; leaving that source loads the classes again anyway.
        if (SelectedSnapshot != null || !IsDataTableSource) PendingLoad = LoadClassesAsync();
    }

    // (Re)build the Suggest-Targets picker from the current snapshot list (newest
    // first). Subscribes each pick so CanDiscover / the count / the hint update live
    // as the user ticks 2-4.
    //
    // `keepTicked` carries the user's ticks across a refresh, by Id — the picks hold
    // NEW SnapshotMeta instances afterwards. Empty (or null) means "first build":
    // only then does the two-newest default apply, which is what makes the default
    // a starting point rather than something that reasserts itself.
    private void RebuildDiscoverPicks(IReadOnlySet<long>? keepTicked = null)
    {
        bool restoring = keepTicked is { Count: > 0 };
        foreach (var p in DiscoverPicks) p.PropertyChanged -= OnDiscoverPickChanged;
        DiscoverPicks.Clear();
        for (int i = 0; i < Snapshots.Count; i++)
        {
            bool ticked = restoring ? keepTicked!.Contains(Snapshots[i].Id) : i < 2;
            var pick = new DiscoverSnapshotPick(Snapshots[i]) { IsSelected = ticked };
            pick.PropertyChanged += OnDiscoverPickChanged;
            DiscoverPicks.Add(pick);
        }
        OnPropertyChanged(nameof(CanDiscover));
        OnPropertyChanged(nameof(SelectedDiscoverCount));
        OnPropertyChanged(nameof(DiscoverHint));
    }

    private void OnDiscoverPickChanged(object? sender, System.ComponentModel.PropertyChangedEventArgs e)
    {
        if (e.PropertyName != nameof(DiscoverSnapshotPick.IsSelected)) return;
        OnPropertyChanged(nameof(CanDiscover));
        OnPropertyChanged(nameof(SelectedDiscoverCount));
        OnPropertyChanged(nameof(DiscoverHint));
    }

    // Per-snapshot class-list cache. A snapshot is write-once / immutable, so its
    // class list never changes — compute it ONCE and reuse for the rest of the
    // session instead of re-running the ~1.7M-row GROUP BY on every dropdown
    // change. Keyed by (snapshotId, arrayMode); pruned in RefreshAsync when a
    // snapshot is deleted. The denylist filter is applied on top of the cached
    // list (so hiding a class never needs a re-scan).
    // [A4-PIVOT-CROSSGAME-ID] Keyed by GAME too: snapshot ids repeat across per-game DBs.
    private readonly Dictionary<(string, long, bool), IReadOnlyList<PivotClassInfo>> _classCache = new();

    private async Task LoadClassesAsync()
    {
        OnPropertyChanged(nameof(CanRunPivot));
        // Supersede any in-flight (stale) class load at ENTRY — the cache-hit and
        // empty early-return paths below must bump this too, so a slower scan
        // started by a prior snapshot bails (id mismatch) instead of clobbering the
        // picker when it finally completes. Bumping only on the cache-MISS path would leave
        // a hole: a miss in flight, then a switch to an ALREADY-cached snapshot, would let
        // the miss complete and overwrite the cached list with the wrong snapshot's.
        int id = ++_classLoadId;
        if (SelectedSnapshot == null) { SelectedClass = null; _allClasses.Clear(); Classes.Clear(); return; }
        long snapId = SelectedSnapshot.Id;
        bool arrayMode = IsArraySource;
        // [A4-PIVOT-CROSSGAME-ID] The game is captured HERE, at load start: a load in flight across a game switch then
        // caches under the game it read from, never under the new one.
        var key = (CurrentPe, snapId, arrayMode);

        // Cache hit → apply instantly, no scan, no thread.
        if (_classCache.TryGetValue(key, out var cachedList))
        {
            ApplyClassList(cachedList);
            StatusText = $"{_allClasses.Count:N0} classes — filter + pick one to pivot.  {CacheNote()}";
            return;
        }

        // Cache miss → scan once. Cancel a prior in-flight load so rapidly
        // changing the snapshot doesn't stack several heavy scans on the pool.
        _classLoadCts?.Cancel();
        _classLoadCts?.Dispose();
        var cts = _classLoadCts = new CancellationTokenSource();
        var ct = cts.Token;
        StatusText = "Loading classes… (first time for this snapshot)";
        try
        {
            // Array mode lists only classes that captured struct-array elements.
            var list = await Task.Run(() => arrayMode
                ? _store.ListPivotArrayClassesAsync(snapId, ct)
                : _store.ListPivotClassesAsync(snapId, ct), ct);
            // Cache BEFORE the supersession guard: the (snapId, arrayMode) key is immutable
            // (write-once snapshot), so a superseded-but-complete result is still correct to
            // cache. This collapses a rapid re-fire to cache hits instead of re-opening the DB
            // every time (defence against any picker re-selection storm hammering the DB).
            _classCache[key] = list;
            if (id != _classLoadId) return;   // superseded -> skip the UI apply only
            ApplyClassList(list);
            StatusText = $"{_allClasses.Count:N0} classes — filter + pick one to pivot.  {CacheNote()}";
        }
        catch (OperationCanceledException)
        {
            // Superseded by a newer selection — leave the status to the new load.
        }
        catch (Exception ex)
        {
            _log.Error(Constants.LogCatView, "Pivot: list classes failed", ex);
            SetError(ex);
        }
    }

    // Apply a (cached or fresh) class list to the picker, filtered by the
    // Pivot-scope denylist. Hidden classes never appear (independent of the
    // SPC / Diff denylists — per-tab isolation).
    private void ApplyClassList(IReadOnlyList<PivotClassInfo> list)
    {
        _allClasses.Clear();
        foreach (var c in list)
            if (!_excludedClasses.Contains(c.ClassName)) _allClasses.Add(c);
        ApplyClassFilter();
    }

    /// <summary>Lightweight memory/cache readout for the status line (the user asked to see
    /// "how much memory is used"). The cached class + per-class field lists live on the managed
    /// heap; this shows the cached-field-set count and the current heap size. Cheap to compute.</summary>
    private string CacheNote()
        => $"({_fieldCache.Count} field-set(s) cached · ~{GC.GetTotalMemory(false) / (1024.0 * 1024.0):N0} MB heap)";

    private void ApplyClassFilter()
    {
        // Filter the class dropdown by space-separated AND terms over the ClassFilter box
        // (each term must hit ClassName or Display, so "attribute set" surfaces
        // "CharacterAttributeSet") — the shared Object Tree filter semantics. The picker
        // binds this filtered Classes collection to a plain ListBox — its Text box is an
        // AutoCompleteBox whose Text ONLY (never SelectedItem) is bound, so the internal
        // Text<->SelectedItem reconciliation that oscillates SelectedClass and freezes the UI
        // never happens. Rebuild via UiCollection.Reset, which DETACHES SelectedClass before
        // mutating the collection — that detach is what makes a per-keystroke rebuild safe
        // (a Clear()/Add() without it drops clicks). Typing here sets
        // SelectedClass=null → no field load, no DB — so filtering never touches the DB.
        var terms = ObjectTreeFilter.SplitTerms(ClassFilter);
        var view = (terms.Length == 0
            ? (IEnumerable<PivotClassInfo>)_allClasses
            : _allClasses.Where(c =>
                ObjectTreeFilter.MatchesAllTerms(terms, c.ClassName, c.Display))).ToList();

        // Skip the rebuild when the filtered set is identical to what's already shown. A spurious
        // re-filter (same text — e.g. fired again right after a click) must NOT Clear()/Add() the
        // collection: the UiCollection.Reset detach below would null SelectedClass and wipe the
        // just-picked class: the click would flicker, then clear, leaving no selection.
        if (Classes.Count == view.Count && Classes.SequenceEqual(view)) return;

        // Genuine filter change: rebuild (the detach is required for Avalonia selection-model
        // safety), then RE-SELECT the previously-picked class if it survived the filter — so even
        // a real filter change can't silently drop a live selection that still matches.
        var keep = SelectedClass;
        UiCollection.Reset(Classes, view, () => SelectedClass = null);
        if (keep != null && Classes.Contains(keep)) SelectedClass = keep;
    }

    // Per-(snapshot, class) field-list cache — same immutability rationale as the
    // class cache: a snapshot's fields for a class never change, so scan once.
    private readonly Dictionary<(string, long, string), IReadOnlyList<PivotFieldInfo>> _fieldCache = new();   // + game

    private async Task LoadFieldsAsync()
    {
        // Supersede any in-flight (stale) field load at ENTRY so a slower scan from
        // a prior class can't clobber the picker — including when the newer class is
        // served from the cache-hit path below (which returns without a scan). Same
        // rationale as LoadClassesAsync: bumping only on cache-MISS left the hole.
        int id = ++_fieldLoadId;
        if (SelectedSnapshot == null || SelectedClass == null)
        {
            SelectedKeyField = null;   // detach selections before clearing bound lists
            SelectedResult = null;
            Fields.Clear(); KeyFieldOptions.Clear(); ClearResults();
            return;
        }
        long snapId = SelectedSnapshot.Id;
        string cls = SelectedClass.ClassName;
        var key = (CurrentPe, snapId, cls);   // [A4-PIVOT-CROSSGAME-ID] captured at load start

        // Cache hit → rebuild the picker instantly (no scan).
        if (_fieldCache.TryGetValue(key, out var cachedFields))
        {
            ApplyFieldList(cachedFields, cls);
            return;
        }

        _fieldLoadCts?.Cancel();   // [W1-PIVOT-LOADCTS] never the class load's
        _fieldLoadCts?.Dispose();
        var cts = _fieldLoadCts = new CancellationTokenSource();
        var ct = cts.Token;
        StatusText = "Loading fields…";
        try
        {
            var fields = await Task.Run(() => _store.ListPivotFieldsAsync(snapId, cls, ct), ct);
            // Cache BEFORE the supersession guard: the (snapId, cls) key is immutable
            // (write-once snapshot), so a superseded-but-complete result is still correct to
            // cache. This collapses a rapid re-fire to cache hits (no repeated OpenAsync) —
            // the defence that makes the ~135/sec DB-open storm impossible regardless of any
            // future picker re-selection storm.
            _fieldCache[key] = fields;
            // A newer class selection superseded us — skip the UI apply only (so a stale load
            // can't wipe the latest); the cache above is still populated.
            if (id != _fieldLoadId) return;
            ApplyFieldList(fields, cls);
        }
        catch (OperationCanceledException)
        {
            // Superseded by a newer class/snapshot selection.
        }
        catch (Exception ex)
        {
            _log.Error(Constants.LogCatView, "Pivot: list fields failed", ex);
            SetError(ex);
        }
    }

    // Rebuild the field picker (+ key suggestion + value pre-ticks) from a cached
    // or freshly-loaded field list. Pure UI work — no DB.
    private void ApplyFieldList(IReadOnlyList<PivotFieldInfo> fields, string cls)
    {
        SelectedKeyField = null;   // detach selections before clearing bound lists
        SelectedResult = null;
        Fields.Clear();
        KeyFieldOptions.Clear();
        ClearResults();
        foreach (var f in fields)
        {
            Fields.Add(new PivotFieldPick(f,
                PivotKeyScorer.KeyScore(f), PivotKeyScorer.ValueScore(cls, f.Name)));
            KeyFieldOptions.Add(f.Label);   // [SNAPDIFF-SHADOWED-PROP] one entry per copy of a shadowed name
        }

        // Suggest a key: pick the best-scoring field. If it scores well, default
        // to Field mode on it; otherwise fall back to Identity.
        var suggested = PivotKeyScorer.SuggestKey(fields);
        if (suggested != null && PivotKeyScorer.KeyScore(suggested) >= 0.5)
        {
            SelectedKeyField = suggested.Label;
            SelectedKeyMode  = "Field";
        }
        else
        {
            SelectedKeyField = KeyFieldOptions.FirstOrDefault();
            SelectedKeyMode  = "Identity (object path)";
        }

        // Pre-tick the most interesting value fields (excludes the key), capped so
        // a wide class doesn't project dozens of columns.
        int ticked = 0;
        foreach (var p in Fields.OrderByDescending(p => p.ValueScore))
        {
            if (ticked >= 3) break;
            if (p.Label == SelectedKeyField) continue;
            if (p.ValueScore >= PropertyScoringTable.InterestingThreshold)
            {
                p.IsValue = true;
                ticked++;
            }
        }
        StatusText = $"{Fields.Count} fields · suggested key: {SelectedKeyField ?? "(none)"}  {CacheNote()}";
    }

    /// <summary>List live DataTable instances (and subclasses) for the DataTable picker.</summary>
    [RelayCommand]
    private async Task RefreshDataTablesAsync()
    {
        if (_dump == null) return;
        try
        {
            var res = await _dump.FindInstancesAsync("DataTable", exactMatch: false, limit: 1000);
            var picks = res.Instances
                .Where(i => i.ClassName.IndexOf("DataTable", StringComparison.OrdinalIgnoreCase) >= 0)
                .OrderBy(i => i.Name, StringComparer.OrdinalIgnoreCase)
                .Select(i => new DataTablePick(i.Name, i.Address, i.ClassName));
            UiCollection.Reset(DataTables, picks, () => SelectedDataTable = null);
            StatusText = $"{DataTables.Count} DataTable(s) found";
        }
        catch (Exception ex)
        {
            _log.Error(Constants.LogCatView, "Pivot: list DataTables failed", ex);
            SetError(ex);
        }
    }

    /// <summary>Walk the selected DataTable and surface its row struct fields as the
    /// value-field picker. RowName is the implicit key — no key discovery needed.</summary>
    private async Task LoadDataTableFieldsAsync()
    {
        // Bump the guard at entry (not after the null-check) so a null/empty
        // selection also supersedes any in-flight load — otherwise a slow load
        // for the previous DataTable could complete and repopulate Fields after
        // the selection was cleared (the same race LoadClasses/Fields guard against).
        int id = ++_fieldLoadId;
        _dataTable = null;
        SelectedKeyField = null;
        SelectedResult = null;
        Fields.Clear();
        KeyFieldOptions.Clear();
        ClearResults();
        OnPropertyChanged(nameof(CanRunPivot));
        if (_dump == null || SelectedDataTable == null) return;

        try
        {
            var dt = await _dump.WalkDataTableRowsAsync(SelectedDataTable.Address, 0, DataTableRowLimit);
            if (id != _fieldLoadId) return;   // a newer DataTable selection superseded us
            _dataTable = dt;

            var fields = DataTablePivotEngine.Fields(dt);
            string structName = dt.RowStructName;
            foreach (var f in fields)
            {
                Fields.Add(new PivotFieldPick(f,
                    PivotKeyScorer.KeyScore(f), PivotKeyScorer.ValueScore(structName, f.Name)));
                KeyFieldOptions.Add(f.Name);
            }

            // Pre-tick the most interesting value fields (there is no key to exclude).
            int ticked = 0;
            foreach (var p in Fields.OrderByDescending(p => p.ValueScore))
            {
                if (ticked >= 3) break;
                if (p.ValueScore >= PropertyScoringTable.InterestingThreshold) { p.IsValue = true; ticked++; }
            }
            // If nothing scored as interesting, tick the first few so Run shows data.
            if (ticked == 0)
                foreach (var p in Fields.Take(3)) p.IsValue = true;

            OnPropertyChanged(nameof(CanRunPivot));
            var trunc = dt.RowCount > dt.Rows.Count ? $" (showing {dt.Rows.Count:N0} of {dt.RowCount:N0})" : "";
            StatusText = $"{(string.IsNullOrEmpty(structName) ? "DataTable" : structName)}: " +
                         $"{dt.Rows.Count:N0} rows{trunc} · key = RowName";
        }
        catch (Exception ex)
        {
            _log.Error(Constants.LogCatView, "Pivot: walk DataTable failed", ex);
            SetError(ex);
        }
    }

    /// <summary>List the captured struct-array fields of the selected class.</summary>
    private async Task LoadArrayFieldsAsync()
    {
        // Bump at entry so a null selection also supersedes in-flight loads.
        int id = ++_arrayFieldLoadId;   // [PIVOT-ARRAY-LOADID] never the class list's counter
        SelectedArrayField = null;   // detach selections before clearing bound lists
        SelectedKeyField = null;
        SelectedResult = null;
        ArrayFields.Clear();
        Fields.Clear();
        KeyFieldOptions.Clear();
        ClearResults();
        OnPropertyChanged(nameof(CanRunPivot));
        if (SelectedSnapshot == null || SelectedClass == null) return;
        long snapId = SelectedSnapshot.Id;
        string cls = SelectedClass.ClassName;
        try
        {
            var list = await Task.Run(() => _store.ListPivotArrayFieldsAsync(snapId, cls));
            if (id != _arrayFieldLoadId) return;   // a newer class, snapshot or source superseded us
            foreach (var af in list) ArrayFields.Add(af);
            // Auto-select the first array field (triggers prop load).
            SelectedArrayField = ArrayFields.FirstOrDefault();
            StatusText = $"{ArrayFields.Count} array field(s) in {cls}";
        }
        catch (Exception ex)
        {
            _log.Error(Constants.LogCatView, "Pivot: list array fields failed", ex);
            SetError(ex);
        }
    }

    /// <summary>List the inner numeric props of the selected struct-array as the
    /// value-field picker. The inner-key value is the implicit group key.</summary>
    private async Task LoadArrayPropsAsync()
    {
        // Bump at entry so a null selection also supersedes in-flight loads.
        int id = ++_fieldLoadId;
        SelectedKeyField = null;
        SelectedResult = null;
        Fields.Clear();
        KeyFieldOptions.Clear();
        ClearResults();
        OnPropertyChanged(nameof(CanRunPivot));
        if (SelectedSnapshot == null || SelectedClass == null || SelectedArrayField == null) return;
        long snapId = SelectedSnapshot.Id;
        string cls = SelectedClass.ClassName;
        string af = SelectedArrayField.ArrayField;
        try
        {
            var props = await Task.Run(() => _store.ListPivotArrayPropsAsync(snapId, cls, af));
            if (id != _fieldLoadId) return;
            foreach (var f in props)
            {
                Fields.Add(new PivotFieldPick(f,
                    PivotKeyScorer.KeyScore(f), PivotKeyScorer.ValueScore(cls, f.Name)));
                KeyFieldOptions.Add(f.Name);
            }
            // Pre-tick interesting inner props; fall back to the first few.
            int ticked = 0;
            foreach (var p in Fields.OrderByDescending(p => p.ValueScore))
            {
                if (ticked >= 3) break;
                if (p.ValueScore >= PropertyScoringTable.InterestingThreshold) { p.IsValue = true; ticked++; }
            }
            if (ticked == 0)
                foreach (var p in Fields.Take(3)) p.IsValue = true;

            OnPropertyChanged(nameof(CanRunPivot));
            string keyName = string.IsNullOrEmpty(SelectedArrayField.InnerKeyName)
                ? "(elem index)" : SelectedArrayField.InnerKeyName;
            StatusText = $"{af}: {Fields.Count} inner prop(s) · key = {keyName}";
        }
        catch (Exception ex)
        {
            _log.Error(Constants.LogCatView, "Pivot: list array props failed", ex);
            SetError(ex);
        }
    }

    /// <summary>The composite Field-mode group key: the primary key field
    /// (<see cref="SelectedKeyField"/>) first, then every additionally-ticked
    /// <see cref="PivotFieldPick.IsKey"/> field in grid order, de-duplicated. A single
    /// entry is plain single-key grouping.</summary>
    private List<string> CollectKeyFields()
    {
        var keys = new List<string>();
        if (!string.IsNullOrEmpty(SelectedKeyField)) keys.Add(SelectedKeyField);
        foreach (var f in Fields)
            if (f.IsKey && !keys.Contains(f.Label)) keys.Add(f.Label);
        return keys;
    }

    /// <summary>[P5-PIVOT-FETCHCAP] The Run status for a snapshot / array pivot. Two caps, two sentences, and both can
    /// fire on one run: the GROUP cap (PivotEngine: the top N groups of a COMPLETE input, every count exact) and the row
    /// FETCH cap (SnapshotStore: the pivot was built over a PREFIX in gobjects_index order, so the instance count, the
    /// group count and every group's count are undercounts -- and a mid-instance break can make a bogus "(missing)"
    /// group). Folding the fetch cap into the group cap's "(capped at 5,000)" would present the prefix as totals.
    /// "Tick only the fields you need", not "fewer": with NO value field ticked every prop is fetched.</summary>
    internal static string PivotRunStatus(PivotResult r, int maxGroups, string groupsNoun, string instancesNoun, string tail)
    {
        var groupCap = r.Truncated ? $" (capped at {maxGroups:N0})" : "";
        var atLeast  = r.FetchCapped ? "≥ " : "";
        var fetch    = r.FetchCapped
            ? $"  ⚠ the snapshot read stopped at its {r.FetchCap:N0}-row fetch cap, so these counts cover a prefix and "
              + "are not totals — tick only the fields you need"
            : "";
        return $"{atLeast}{r.GroupCount:N0} {groupsNoun}{groupCap} from {atLeast}{r.InstanceCount:N0} {instancesNoun} · {tail}{fetch}";
    }

    [RelayCommand]
    private async Task RunPivotAsync()
    {
        if (!CanRunPivot) return;
        // Cancel a prior in-flight pivot before starting a new one.
        _pivotCts?.Cancel();
        _pivotCts?.Dispose();
        var cts = _pivotCts = new CancellationTokenSource();
        var ct = cts.Token;

        ClearError();
        IsBusy = true;
        StatusText = "Running pivot…";
        SelectedResult = null;   // detach before clearing the bound results grid
        ClearResults();
        // [W1-PIVOT-SESSION] The launch this run's addresses belong to, taken BEFORE the first await:
        // a DataTable run walks the live process; a snapshot run reads the snapshot's launch.
        string runSession = IsDataTableSource ? _currentSessionId : (SelectedSnapshot?.GameSessionId ?? "");
        try
        {
            if (IsDataTableSource)
            {
                // Zero-config: RowName is the key, every row its own group.
                var valueFields = Fields.Where(f => f.IsValue).Select(f => f.Name).ToList();
                var res = DataTablePivotEngine.Build(_dataTable!, valueFields);
                SetResults(res.Rows, runSession);
                // [W1-DT-TRUNC] The load says "(showing N of M)" for a capped page, so the Run must not print a bare
                // row count over it. Same wording as the load.
                var dtTrunc = _dataTable!.RowCount > _dataTable.Rows.Count
                    ? $" (showing {_dataTable.Rows.Count:N0} of {_dataTable.RowCount:N0})" : "";
                StatusText = $"{res.GroupCount:N0} rows{dtTrunc} · key = RowName · {_dataTable!.RowStructName}";
                return;
            }

            if (IsArraySource)
            {
                // Group struct-array elements by inner-key value (reorder-immune).
                var aq = new ArrayPivotQuery
                {
                    SnapshotId = SelectedSnapshot!.Id,
                    ClassName  = SelectedClass!.ClassName,
                    ArrayField = SelectedArrayField!.ArrayField,
                    ValueProps = Fields.Where(f => f.IsValue).Select(f => f.Name).ToList(),
                };
                var arrRes = await Task.Run(() => _store.PivotArrayAsync(aq, ct), ct);
                SetResults(arrRes.Rows, runSession);
                string keyName = string.IsNullOrEmpty(SelectedArrayField.InnerKeyName)
                    ? "elem index" : SelectedArrayField.InnerKeyName;
                StatusText = PivotRunStatus(arrRes, aq.MaxGroups, $"{keyName} group(s)", "elements", aq.ArrayField);
                return;
            }

            var query = new PivotQuery
            {
                SnapshotId  = SelectedSnapshot!.Id,
                ClassName   = SelectedClass!.ClassName,
                KeyMode     = IsFieldKeyMode ? PivotKeyMode.Field : PivotKeyMode.Identity,
                KeyField    = SelectedKeyField ?? "",
                KeyFields   = IsFieldKeyMode ? CollectKeyFields() : new List<string>(),
                ValueFields = Fields.Where(f => f.IsValue).Select(f => f.Label).ToList(),
            };
            foreach (var f in Fields)   // [SNAPDIFF-SHADOWED-PROP] which labels name one copy of a shadowed name
                if (f.Info.Shadowed) query.ShadowedFields[f.Label] = f.Info;
            var snapRes = await Task.Run(() => _store.PivotAsync(query, ct), ct);
            SetResults(snapRes.Rows, runSession);

            var keyDesc = IsFieldKeyMode ? $"key={string.Join(" · ", query.EffectiveKeyFields)}" : "identity";
            StatusText = PivotRunStatus(snapRes, query.MaxGroups, "groups", "instances", keyDesc);   // [P5-PIVOT-FETCHCAP]
        }
        catch (OperationCanceledException)
        {
            StatusText = "Pivot cancelled.";
        }
        catch (Exception ex)
        {
            _log.Error(Constants.LogCatView, "Pivot: run failed", ex);
            SetError(ex);
            StatusText = "Pivot failed.";
        }
        finally
        {
            if (ReferenceEquals(_pivotCts, cts))
            {
                IsBusy = false;
                _pivotCts.Dispose();
                _pivotCts = null;
            }
        }
    }

    private void ClearDiscovered()
    {
        _discoverCts?.Cancel();
        SelectedDiscoverResult = null;   // detach before clearing the bound grid
        DiscoverResults.Clear();
        _discoverNewestId = null;
        DiscoverStatus = "";
    }

    /// <summary>Change-driven discovery: rank the (class, prop) targets that moved
    /// between the two chosen snapshots. The result feeds the pivot via "Use →".</summary>
    [RelayCommand]
    private async Task RunDiscoverAsync()
    {
        if (!CanDiscover) return;
        _discoverCts?.Cancel();
        _discoverCts?.Dispose();
        var cts = _discoverCts = new CancellationTokenSource();
        var ct = cts.Token;

        ClearError();
        IsDiscovering = true;
        DiscoverStatus = "Scanning for changes…";
        SelectedDiscoverResult = null;   // detach before clearing the bound grid
        DiscoverResults.Clear();
        try
        {
            // Order the ticked snapshots chronologically (lower id = older) so the
            // value sequence + direction (↑/↓) read oldest → newest. The newest is the
            // pivot target (its values + addresses are current).
            var selected = DiscoverPicks.Where(p => p.IsSelected).OrderBy(p => p.Id).ToList();
            _discoverNewestId = selected[^1].Id;

            var query = new DiscoveryQuery
            {
                JoinMode        = SpcJoinMode.Strict,
                ExcludedClasses = _excludedClasses.Count > 0 ? _excludedClasses : null,
                MaxResults      = 200,
            };
            foreach (var p in selected) query.SnapshotIds.Add(p.Id);

            var res = await Task.Run(() => _store.DiscoverChangesAsync(query, ct), ct);
            ct.ThrowIfCancellationRequested();   // another game connected meanwhile: these are not its targets
            foreach (var row in res.Rows) DiscoverResults.Add(row);

            var trunc = res.Truncated ? $" (top {res.Rows.Count:N0} of {res.ChangedGroups:N0})" : "";
            DiscoverStatus = res.Rows.Count == 0
                ? "No fields changed across the selected snapshots."
                : $"{res.ChangedGroups:N0} changed target(s){trunc} — pick one, then Use →.";
        }
        catch (OperationCanceledException)
        {
            DiscoverStatus = "Discovery cancelled.";
        }
        catch (Exception ex)
        {
            _log.Error(Constants.LogCatView, "Pivot: discovery failed", ex);
            SetError(ex);
            DiscoverStatus = "Discovery failed.";
        }
        finally
        {
            if (ReferenceEquals(_discoverCts, cts))
            {
                IsDiscovering = false;
                _discoverCts.Dispose();
                _discoverCts = null;
            }
        }
    }

    /// <summary>"Use →": take a discovered candidate and pivot it — switch to the
    /// newer snapshot of the discovery pair, select the candidate's class, tick its
    /// property, and run the pivot so the grouped result appears immediately. This
    /// is the payoff: the user never had to know the class or key up front.</summary>
    [RelayCommand]
    public async Task UseDiscoverCandidateAsync(DiscoveryCandidate? cand)
    {
        if (cand == null) return;
        try
        {
            ClearError();
            // [PIVOT-USE-STALE-SNAPSHOT-2026-12-30] The target is the list's own instance, and it can be gone.
            var target = SelectedSnapshot;
            if (_discoverNewestId is long newest)
            {
                target = Snapshots.FirstOrDefault(s => s.Id == newest);
                if (target == null)
                {
                    // A class list still loading ends with a status of its own, over this one.
                    if (PendingLoad is { } loading) { try { await loading; } catch { /* surfaced via SetError */ } }
                    StatusText = Res.Get("str.Pivot.Discover.SnapshotGone");
                    return;
                }
            }
            // [W1-DISCOVER-ARRAY] A struct-array element lives in the array's rows, never in the
            // scalar field list, so it pivots through the Snapshot Array source.
            if (!string.IsNullOrEmpty(cand.ArrayField))
            {
                await UseArrayDiscoverCandidateAsync(cand, target);
                return;
            }
            SelectedSource = "Snapshot";
            if (target != null && !ReferenceEquals(SelectedSnapshot, target))
                SelectedSnapshot = target;    // triggers the class load
            var pending = PendingLoad;
            if (pending != null) { try { await pending; } catch { /* surfaced via SetError */ } }

            if (SelectedSnapshot == null)
            {
                StatusText = "No snapshot selected — capture one first.";
                return;
            }
            if (await SelectClassAndTickPropAsync(cand.ClassName, cand.PropName, cand.PropOffset))
            {
                // The discovered property IS the thing the user wants to watch, so
                // always project it — and group by Identity so its value shows per
                // instance. (Don't let the key auto-suggester consume the discovered
                // property as the group key, which would hide its value in Identity
                // mode / collapse it in Field mode.)
                SelectedKeyMode = "Identity (object path)";
                var pick = HandedOffField(cand.PropName, cand.PropOffset);
                if (pick == null)
                {
                    // [W1-DISCOVER-ARRAY] Say so, and run nothing: a pivot of the pre-ticked fields
                    // under a normal status line read as the candidate's own result.
                    StatusText = $"'{cand.PropName}' is not a pivotable field of {cand.ClassName} in this snapshot.";
                    return;
                }
                pick.IsValue = true;
                await RunPivotAsync();        // show the grouped pivot of the target now
            }
        }
        catch (Exception ex)
        {
            _log.Error(Constants.LogCatView, $"Pivot: use discovery candidate {cand.ClassName}.{cand.PropName} failed", ex);
            SetError(ex);
        }
    }

    // [W1-DISCOVER-ARRAY] "Use →" for a struct-array element ("Cargo[1].Quantity"): select the class in
    // the Snapshot Array source, then the candidate's OWN array (the array-field load auto-selects the
    // first one), tick its inner prop and run. Every step that finds nothing says so and runs nothing.
    private async Task UseArrayDiscoverCandidateAsync(DiscoveryCandidate cand, SnapshotMeta? target)
    {
        if (!string.IsNullOrEmpty(ClassFilter))
        {
            _classFilterMemory.Flush();
            ClassFilter = "";   // the target class must be visible in the picker
        }
        SelectedSource = "Snapshot Array";          // reloads the class list to array classes
        if (target != null && !ReferenceEquals(SelectedSnapshot, target))
            SelectedSnapshot = target;
        await SettleLoadsAsync();
        if (SelectedSnapshot == null)
        {
            StatusText = "No snapshot selected — capture one first.";
            return;
        }

        var cls = _allClasses.FirstOrDefault(c => c.ClassName == cand.ClassName);
        if (cls == null)
        {
            StatusText = $"'{cand.ClassName}' has no captured struct arrays in the selected snapshot.";
            return;
        }
        if (!ReferenceEquals(SelectedClass, cls)) SelectedClass = cls;   // loads its array fields
        await SettleLoadsAsync();

        var arr = ArrayFields.FirstOrDefault(a => a.ArrayField == cand.ArrayField);
        if (arr == null)
        {
            StatusText = $"Array '{cand.ArrayField}' of {cand.ClassName} is not in the selected snapshot.";
            return;
        }
        if (!ReferenceEquals(SelectedArrayField, arr)) SelectedArrayField = arr;   // loads its props
        await SettleLoadsAsync();

        var pick = Fields.FirstOrDefault(f => f.Name == cand.InnerProp);
        if (pick == null)
        {
            StatusText = $"'{cand.PropName}' has no pivotable inner field in the selected snapshot.";
            return;
        }
        pick.IsValue = true;
        await RunPivotAsync();
    }

    // A load can start the next one (the array-field load auto-selects a field, which loads its
    // props), so await until PendingLoad stops changing. Bounded: the chain is at most three deep.
    private async Task SettleLoadsAsync()
    {
        for (int i = 0; i < 4; i++)
        {
            var pending = PendingLoad;
            if (pending == null) return;
            try { await pending; } catch { /* surfaced via SetError */ }
            if (ReferenceEquals(pending, PendingLoad)) return;
        }
    }

    /// <summary>Cancel an in-flight pivot run, discovery, AND any class/field list
    /// load — called when the user navigates away from the Class Pivot tab so a
    /// heavy GROUP BY / scan doesn't keep burning CPU.</summary>
    public void CancelPendingWork()
    {
        _pivotCts?.Cancel();
        _classLoadCts?.Cancel();
        _fieldLoadCts?.Cancel();
        _discoverCts?.Cancel();
    }

    // Full (unfiltered) result set; Results is the filtered view bound to the grid.
    private readonly List<PivotResultRow> _allResults = new();

    /// <summary>Take the pivot's rows down: the grid's, the ones the result filter reads, and the launch they came from
    /// [PIVOT-OLD-ROWS-BACK-2026-12-30].</summary>
    private void ClearResults()
    {
        _allResults.Clear();
        _resultsSessionId = "";
        Results.Clear();
        RaiseResultRowActionGates();
    }

    // Store the pivot output + apply the current result filter into the bound grid. `sessionId` is the
    // launch the rows' addresses belong to ([W1-PIVOT-SESSION]).
    private void SetResults(IEnumerable<PivotResultRow> rows, string sessionId)
    {
        _allResults.Clear();
        _allResults.AddRange(rows);
        _resultsSessionId = sessionId;
        ApplyResultFilter();
        RaiseResultRowActionGates();
    }

    // Filter the results grid by space-separated AND terms over key + values (each term
    // must hit KeyValue or ValuesDisplay). Empty filter shows all. Detaches the selection
    // before a rebuild (selection-model safe); the same rows are not rebuilt.
    private void ApplyResultFilter()
    {
        var terms = ObjectTreeFilter.SplitTerms(ResultFilter);
        IEnumerable<PivotResultRow> view = _allResults;
        if (terms.Length > 0)
            view = _allResults.Where(r =>
                ObjectTreeFilter.MatchesAllTerms(terms, r.KeyValue, r.ValuesDisplay));
        ResultsView.Update(Results, view.ToList(), () => SelectedResult = null, ResultFilter);
    }

    /// <summary>Keeps the results grid's selection and scroll position across filter edits
    /// [KEYWORD-BOX-VIEW-KEEP]; the panel attaches the grid to it.</summary>
    public FilterViewKeeper ResultsView { get; } = new();

    /// <summary>Open the selected group's representative object in Live Walker.</summary>
    [RelayCommand]
    private void OpenInLiveWalker(PivotResultRow? row)
    {
        if (row == null || row.IsDataTableRow || string.IsNullOrEmpty(row.ObjAddr)) return;
        NavigateToInstance?.Invoke(row.ObjAddr);
    }

    /// <summary>Locate the selected group's representative object via the GWorld graph.</summary>
    [RelayCommand]
    private void LocateResultInGWorld(PivotResultRow? row)
    {
        if (row == null || row.IsDataTableRow || string.IsNullOrEmpty(row.ObjAddr)) return;
        LocateInGWorld?.Invoke(row.ObjAddr);
    }

    /// <summary>Engine-rooted locate — not gated on GWorld (the DLL reports no_engine).</summary>
    [RelayCommand]
    private void LocateResultInGameEngine(PivotResultRow? row)
    {
        if (row == null || row.IsDataTableRow || string.IsNullOrEmpty(row.ObjAddr)) return;
        LocateInGameEngine?.Invoke(row.ObjAddr);
    }

    /// <summary>[AOBM-OBJECT-HEX] The representative instance in CE's hex view.</summary>
    [RelayCommand]
    private async Task HexResultAsync(PivotResultRow? row)
    {
        if (row == null || !CanUseResultRowActions || string.IsNullOrEmpty(row.ObjAddr)) return;
        StatusText = await AobMakerActions.HexAsync(AobMaker, row.ObjAddr, row.KeyValue, _log);
    }

    /// <summary>Copy the row's address to the clipboard: a representative instance's base, or a DataTable row's
    /// struct data.</summary>
    [RelayCommand]
    private async Task CopyAddressAsync(PivotResultRow? row)
    {
        if (row == null || _platform == null || string.IsNullOrEmpty(row.ObjAddr)) return;
        try
        {
            var hex = row.ObjAddr.StartsWith("0x", StringComparison.OrdinalIgnoreCase)
                ? row.ObjAddr.Substring(2) : row.ObjAddr;
            bool copied = await _platform.CopyToClipboardAsync(hex);
            StatusText = copied ? $"Copied {hex}  ({row.KeyValue})" : ClipboardConvenience.NotCopiedText(hex);
        }
        catch (Exception ex)
        {
            _log.Error(Constants.LogCatView, "Pivot: copy address failed", ex);
        }
    }
}
