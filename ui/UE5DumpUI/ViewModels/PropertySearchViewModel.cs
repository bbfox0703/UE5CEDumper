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
/// ViewModel for the Property Search panel.
/// Searches property names + types across all UClass objects, plus a
/// client-side filter over already-fetched results so refining a hit
/// list doesn't need another DLL roundtrip.
/// </summary>
public partial class PropertySearchViewModel : ViewModelBase, IDisposable
{
    private readonly IDumpService _dump;
    private readonly ILoggingService _log;
    private readonly IAobMakerBridge? _aobMaker;

    /// <summary>[PROPSEARCH-FREEZE-STALE-AOBMAKER] The app's shared "is the plugin reachable" flag. Freeze follows it
    /// and this panel probes through it: a flag of its own would go stale whenever someone else learned the news, and
    /// a disabled button cannot reach the probe its click would run. Probing through it also keeps one cooldown, and
    /// one probe in flight, for every panel that follows it.</summary>
    private readonly AobMakerStatus _aobStatus;
    private readonly IPlatformService? _platform;
    private readonly IExperimentalGate? _experimentalGate;

    [ObservableProperty] private bool _isAobMakerAvailable;

    /// <summary>
    /// The Freeze button's tooltip: what it does, or, while the plugin is out of reach, why, in
    /// <see cref="AobMakerUnavailable"/>'s sentence for the bridge's last failure (a busy or refused pipe is not a
    /// missing plugin). Repaints on the flag and on a new reason with the flag unchanged.
    /// </summary>
    public string FreezeUnavailableTooltip => IsAobMakerAvailable
        ? "Generate an AA Script that locks this property across all live instances"
        : AobMakerUnavailable.Text(_aobMaker) + " — Freeze adds its AA Script to the open CE table through the plugin.";

    partial void OnIsAobMakerAvailableChanged(bool value)
        => OnPropertyChanged(nameof(FreezeUnavailableTooltip));

    [ObservableProperty] private string _searchQuery = "";
    [ObservableProperty] private string _typeFilter = "";
    [ObservableProperty] private string _resultFilter = "";
    [ObservableProperty] private bool _gameClassesOnly = true;

    /// <summary>
    /// Opt-in deep descent: when on, the search ALSO walks nested struct
    /// members + struct-typed container elements (TArray/TSet&lt;FStruct&gt;,
    /// TMap&lt;K,FStruct&gt;) so a field buried at e.g.
    /// SaveSlotList[].MsTuneData.GP becomes findable by name. Default off
    /// because the schema descent is slower and surfaces synthetic dotted-path
    /// rows; the fast shallow direct-field search is the default behaviour.
    /// </summary>
    [ObservableProperty] private bool _deepSearch;

    /// <summary>Configurable result cap. The class walk is always exhaustive; this only
    /// bounds the returned list. Clamped 100..50000 by the NumericUpDown and again DLL-side.
    ///
    /// <para>[PROPSEARCHCAP-2026-08-19] The user's lever over the cap. The wire default of
    /// 200 is very low for a query like <c>Health</c> on a real game, so a wanted field can
    /// sit past the cap; without a Max on this panel the user could do nothing about it, and
    /// advice to "raise Max" would name a control the panel lacks. With it, the advice names
    /// a real lever — see the cap suffix in <c>SearchAsync</c>.</para>
    ///
    /// <para>⚠ Default stays <b>200</b>, deliberately, and is NOT raised to Instance Finder's
    /// 5000. Property search returns a row per matching property per class and resolves a
    /// preview value for each, so its rows are far heavier than an instance address; the point
    /// of this work is that the user can raise it when they need to, not that everyone pays
    /// for it by default.</para></summary>
    [ObservableProperty] private int _propertySearchCap = Constants.DefaultPropertySearchCap;

    /// <inheritdoc cref="PropertySearchCap"/>
    /// <remarks>[SNAPINTERVAL-2026-08-20] façade — NumericUpDown.Value is decimal? and an
    /// emptied box drives it to null, which a compiled binding cannot convert to int. Absorbs
    /// the empty box only; the range belongs to the control's Minimum/Maximum. Notifies
    /// UNCONDITIONALLY so a rejected entry repaints instead of leaving the box blank while a
    /// different value is in force. See Helpers/NumericInput.cs.</remarks>
    public decimal? PropertySearchCapValue
    {
        get => (decimal)PropertySearchCap;
        set
        {
            PropertySearchCap = NumericInput.KeepCurrentIfEmpty(value, PropertySearchCap);
            OnPropertyChanged();
        }
    }

    partial void OnPropertySearchCapChanged(int value) => OnPropertyChanged(nameof(PropertySearchCapValue));

    [ObservableProperty] private bool _isSearching;
    [ObservableProperty] private string _statusText = "";
    [ObservableProperty] private ObservableCollection<PropertySearchMatch> _results = new();
    /// <summary>Keeps the results grid's selection and scroll position across filter edits
    /// [KEYWORD-BOX-VIEW-KEEP]; the panel attaches it.</summary>
    public FilterViewKeeper ResultsView { get; } = new();
    [ObservableProperty] private bool _isXrefBatchRunning;
    [ObservableProperty] private PropertySearchMatch? _selectedResult;

    /// <summary>
    /// Curated FProperty type names for the Type Filter autocomplete.
    /// Sorted alphabetically so the dropdown is predictable. Most users
    /// won't remember type spellings ("MulticastSparseDelegateProperty")
    /// — typing "sp", "del", "opt", "weak" etc. should narrow quickly.
    /// </summary>
    public string[] PropertyTypeSuggestions { get; } =
    [
        // Numerics
        "BoolProperty",
        "ByteProperty",
        "DoubleProperty",
        "FloatProperty",
        "Int8Property",
        "Int16Property",
        "Int64Property",
        "IntProperty",
        "UInt16Property",
        "UInt32Property",
        "UInt64Property",
        // Strings -- UE 5.5 added the narrow FUtf8String / FAnsiString [VND9-04]
        "AnsiStrProperty",
        "NameProperty",
        "StrProperty",
        "TextProperty",
        "Utf8StrProperty",
        // Pointers
        "ClassProperty",
        "InterfaceProperty",
        "ObjectProperty",
        // Weak / soft / lazy -- and UE 4.11-4.17's soft pointers, before 4.18 renamed them [UE4-ASSETPTR-EXPORTS]
        "AssetClassProperty",
        "AssetObjectProperty",
        "LazyObjectProperty",
        "SoftClassProperty",
        "SoftObjectProperty",
        "WeakObjectProperty",
        // Containers
        "ArrayProperty",
        "MapProperty",
        "SetProperty",
        // Structs / enums
        "EnumProperty",
        "StructProperty",
        // Delegates
        "DelegateProperty",
        "MulticastDelegateProperty",
        "MulticastInlineDelegateProperty",
        "MulticastSparseDelegateProperty",
        // UE 5.2+ / rare
        "FieldPathProperty",
        "OptionalProperty",
    ];

    /// <summary>
    /// Full result set as last returned by the DLL — `Results` is a
    /// possibly-filtered view of this. Kept private so binding consumers
    /// always see the filtered subset.
    /// </summary>
    private List<PropertySearchMatch> _allResults = new();

    /// <summary>Debounce timer for client-side ResultFilter typing.</summary>
    private System.Threading.Timer? _resultFilterDebounce;
    /// <summary>Per-keyword LRU memory for the ResultFilter box. The match count is
    /// client-side (synchronous after ApplyResultFilter), so it uses Schedule, not Commit.</summary>
    private readonly KeywordSearchMemory _resultFilterMemory;
    public ObservableCollection<string> ResultFilterHistory => _resultFilterMemory.History;
    private bool _disposed;

    /// <summary>
    /// Event raised when user wants to find instances of a class in Instance Finder.
    /// </summary>
    public event Action<string>? NavigateToInstanceFinder;

    /// <summary>
    /// Event raised when user wants to navigate to a class address in Live Walker.
    /// </summary>
    public event Action<string>? NavigateToLiveWalker;

    /// <summary>Raised to pivot the selected property in the experimental Class
    /// Pivot tab (className, propName, propOffset): the right-click handoff.</summary>
    public event Action<string, string, int>? NavigateToPivot;

    /// <summary>Gates the "Pivot this property" context-menu item — set true only
    /// when the experimental Class Pivot tab is available. Mirrors the gate so the
    /// handoff stays invisible when experimental features are off.</summary>
    [ObservableProperty] private bool _pivotEnabled;

    /// <summary>Client-side class-noise filter: hides ticked classes (UI widgets,
    /// sound, system components) from <see cref="Results"/>. Lives over the full
    /// <see cref="_allResults"/> set; ticking re-runs <see cref="ApplyResultFilter"/>.</summary>
    public ClassFacetFilter ClassFilter { get; }

    /// <summary>Live "N hidden by class filter" note (empty when nothing hidden) —
    /// lets the user tell an empty grid caused by a stale class exclusion from a
    /// genuine miss. Recomputed by <see cref="ApplyResultFilter"/>.</summary>
    [ObservableProperty] private string _classFilterNote = "";

    public PropertySearchViewModel(IDumpService dump, ILoggingService log,
                                   IAobMakerBridge? aobMaker = null,
                                   IPlatformService? platform = null,
                                   IExperimentalGate? experimentalGate = null,
                                   AobMakerStatus? aobStatus = null)
    {
        _dump = dump;
        _log = log;
        _aobMaker = aobMaker;
        if (aobStatus == null)
        {
            // Built without the app's status (tests): one of its own, seeded from the bridge's cached value so the
            // first paint of the panel isn't always "unavailable".
            aobStatus = new AobMakerStatus(aobMaker);
            aobStatus.Apply(aobMaker?.IsAvailable ?? false);
        }
        _aobStatus = aobStatus;
        _aobStatus.PropertyChanged += OnSharedAobMakerChanged;
        // From the status, not the bridge: this panel follows the status's CHANGES, so a different start would stay
        // wrong until it changed again. The pipe probe itself happens lazily in RefreshAobMakerAvailabilityAsync.
        _isAobMakerAvailable = _aobStatus.IsAvailable;
        _platform = platform;
        _experimentalGate = experimentalGate;
        _resultFilterMemory = new KeywordSearchMemory(() => (ResultFilter, Results.Count > 0));
        if (_experimentalGate != null)
            _experimentalGate.Changed += OnExperimentalGateChanged;
        ClassFilter = new ClassFacetFilter(ApplyResultFilter)
        {
            AutoDetectProvider = async names =>
                (await _dump.DetectNoiseClassesAsync(names))
                    .Select(n => (n.ClassName, n.IsNoise, n.Reason)).ToList(),
        };
    }

    /// <summary>[R7-D-08] The re-read <see cref="OnConnected"/> started. A test seam: production code never awaits
    /// it.</summary>
    internal Task ConnectPrime { get; private set; } = Task.CompletedTask;

    /// <summary>[R7-D-08] Called once a (re)connected session's DLL is scanned. The DLL's force-holds survive a pipe drop
    /// and a UI restart, and <see cref="ClearOnDisconnect"/> emptied the mirror, so without this the Forced fields strip
    /// (and its Release / Clear all) stayed hidden while the DLL kept writing -- only the Teleport Stealth card re-read
    /// its hold on connect. Fire-and-forget: RefreshForcedFieldsAsync logs its own failure.</summary>
    public void OnConnected() => ConnectPrime = RefreshForcedFieldsAsync();

    /// <summary>Drop search results + the forced-fields mirror so a reconnect never
    /// shows rows (and live UClass* addresses) from the previous game.
    /// Client-side ONLY: this clears the mirror without calling the (gone) pipe — do NOT reset holds here. The DLL's
    /// force-holds SURVIVE a pipe drop (they end with a release or the DLL's own shutdown), which is why
    /// the Stealth card re-reads them on connect [A4-STEALTH-PRIME], and <see cref="OnConnected"/> re-reads this
    /// panel's list [R7-D-08].</summary>
    public void ClearOnDisconnect()
    {
        _xrefBatchCts?.Cancel();
        _xrefBatchCts = null;   // a batch still unwinding writes nothing over what this clears
        SelectedResult = null;   // detach before clearing the selection-bound grid
        _allResults = new List<PropertySearchMatch>();
        Results.Clear();
        ClassFilter.Reset();
        ClassFilterNote = "";
        ForcedFields.Clear();
        HasForcedFields = false;
        StatusText = "";
    }

    /// <summary>
    /// Re-probe AOBMaker pipe so the Freeze button enablement reflects the
    /// current state. Through the shared status: its cooldown prevents pipe spam on rapid interactions, and a probe
    /// already waiting on the pipe answers this caller too, rather than the answer from before it.
    /// </summary>
    public async Task RefreshAobMakerAvailabilityAsync()
        => IsAobMakerAvailable = await _aobStatus.RefreshAsync();

    /// <summary>[PROPSEARCH-FREEZE-STALE-AOBMAKER] Take what a push learned, and tell the shared status. Its change
    /// comes back through <see cref="OnSharedAobMakerChanged"/> with the same value, which raises nothing.</summary>
    private void PublishAobMaker(bool available)
    {
        IsAobMakerAvailable = available;
        _aobStatus.Apply(available);
    }

    /// <summary>[PROPSEARCH-FREEZE-STALE-AOBMAKER] Follow what any other probe or push learned. Not gated by the
    /// cooldown: the news is free, only a probe costs a pipe connect.</summary>
    private void OnSharedAobMakerChanged(object? sender, System.ComponentModel.PropertyChangedEventArgs e)
    {
        if (e.PropertyName == nameof(AobMakerStatus.IsAvailable))
            IsAobMakerAvailable = _aobStatus.IsAvailable;
        // The status repaints its own tip on every probe or push, a new reason with the flag unchanged included; the
        // Freeze tooltip names the same reason.
        else if (e.PropertyName == nameof(AobMakerStatus.DllTip))
            OnPropertyChanged(nameof(FreezeUnavailableTooltip));
    }

    /// <summary>
    /// Raised when the ViewModel wants the View to show a modal dialog to
    /// collect a freeze value. The View handles the actual dialog creation
    /// (so the VM stays View-free / testable) and resolves the task with the
    /// validated Lua literal, or null on cancel.
    /// </summary>
    public Func<PropertySearchMatch, Task<string?>>? FreezeValuePrompt { get; set; }

    /// <summary>
    /// Prompt for a value, generate a freeze script for the row and push it to CE
    /// through AOBMaker. The outcome is reported on <see cref="StatusText"/>, the
    /// same line the search uses; a cancelled prompt says nothing.
    /// </summary>
    [RelayCommand]
    private async Task CopyFreezeScriptAsync(PropertySearchMatch? match)
    {
        if (match == null || RefuseNested(match)) return;
        if (_aobMaker == null)
        {
            StatusText = "Freeze unavailable — no AOBMaker bridge wired";
            return;
        }
        if (!FreezeScriptGenerator.IsTypeSupported(match.PropType))
        {
            StatusText = $"Freeze does not support {match.PropType} (numbers, bools and enums only)";
            return;
        }
        // A bool with neither the DLL's bool_native nor a single-bit mask has an UNRESOLVED
        // layout: its byte may hold up to 8 packed bools, and the helper's whole-byte write
        // would stamp the siblings every tick. Refuse before asking for a value -- the same
        // rule the Live Walker's editor applies. [BOOL-NATIVE-SEARCH]
        if (FreezeScriptGenerator.IsUnresolvedBool(match.PropType, match.BoolNative, match.BoolFieldMask))
        {
            StatusText = $"Not frozen: {match.PropName}'s bit could not be resolved on this engine — "
                       + "its byte may hold up to 8 packed bools, and freezing it whole would stamp its neighbours.";
            return;
        }
        if (FreezeValuePrompt == null)
        {
            StatusText = "Freeze unavailable — value prompt not wired";
            return;
        }

        // Refresh availability synchronously so the user sees fresh state
        // (the cooldown skips actual network if recent).
        await RefreshAobMakerAvailabilityAsync();
        if (!IsAobMakerAvailable)
        {
            StatusText = FreezeNotReachableText(_aobMaker);   // why, as the push's own failure line says it
            return;
        }

        string? literal;
        try
        {
            literal = await FreezeValuePrompt(match);
        }
        catch (Exception ex)
        {
            StatusText = $"Freeze dialog error: {ex.Message}";
            return;
        }
        if (literal == null) return;  // user cancelled

        var p = BuildFreezeParams(match, literal);
        var script = FreezeScriptGenerator.Generate(p);
        var description = $"Freeze: {p.ClassName}::{p.PropertyName} = {literal}";

        SymbolScriptResult pushed;
        try
        {
            pushed = await _aobMaker.CreateAAScriptDetailedAsync(description, script, autoActivate: false);
        }
        catch (Exception ex)
        {
            StatusText = $"Freeze send error: {ex.Message}";
            return;
        }
        finally
        {
            PublishAobMaker(_aobMaker?.IsAvailable ?? false);
        }

        // [PROPSEARCH-FREEZE-STALE-AOBMAKER] The detailed call, so the line can say which failure it was: otherwise a dead
        // pipe (inside the cooldown, or with Cheat Engine closed while the value dialog was open) reads as a rejection,
        // and no reply reads as "not sent" although the plugin may have made the record after the wait gave up.
        StatusText = pushed.Created
            ? $"Freeze script created in CE: {description}"
            : pushed.TimedOut
                ? FreezeTimedOutText
            : pushed.Message is { } why
                ? FreezeNotAddedText(why)
            : IsAobMakerAvailable   // a reply arrived; only a connect that failed leaves the bridge unavailable
                ? "Freeze script not sent — AOBMaker rejected the request"
                : FreezeNotReachableText(_aobMaker);
    }

    internal const string KeyFreezeNotReachable = "str.PropertySearch.FreezeNotReachable";

    /// <summary>A Freeze whose push found the plugin unreachable, with the reason the bridge recorded.</summary>
    internal static string FreezeNotReachableText(IAobMakerBridge? bridge)
        => AobMakerStatus.Say(KeyFreezeNotReachable, "Freeze script not sent: {0}", AobMakerUnavailable.Text(bridge));

    internal const string KeyFreezeTimedOut = "str.PropertySearch.FreezeTimedOut";

    /// <summary>No reply is not "nothing was added": the plugin may have made the record after the wait gave up
    /// (AOBMaker reply section 3 rule 8), and a second press would add a second one. The bridge reports a pipe that
    /// broke after the request the same way, so the line names both causes.</summary>
    internal static string FreezeTimedOutText => AobMakerStatus.Say(KeyFreezeTimedOut,
        "⚠ No reply from Cheat Engine for the Freeze script (it timed out, or the pipe closed): it may still have been "
        + "added. Check Cheat Engine's address list before sending it again.");

    internal const string KeyFreezeNotAdded = "str.PropertySearch.FreezeNotAdded";

    /// <summary>A refusal that carried its reason says it; the reason's own closing period is dropped, as the sentence
    /// adds one.</summary>
    internal static string FreezeNotAddedText(string why) => AobMakerStatus.Say(KeyFreezeNotAdded,
        "⚠ The Freeze script was not added to Cheat Engine: {0}.", why.TrimEnd('.'));

    /// <summary>
    /// Map one search-result row + the dialog's validated literal onto the generator's
    /// input bundle.
    ///
    /// <para><c>internal static</c> so a test can assert the mapping directly, rather
    /// than needing the AOBMaker bridge and a modal dialog. It carries
    /// <see cref="PropertySearchMatch.PropSize"/> through, so the writer has the
    /// engine-reported width (an <c>enum class : uint8</c> is one byte, not four). <paramref name="literal"/>
    /// was validated by <see cref="Views.FreezeValueDialog"/> against
    /// <see cref="Views.FreezeValueDialog.HelperTypeFor"/> of this same match, so the
    /// value and the writer agree only as long as this keeps passing the size.</para>
    /// </summary>
    internal static FreezeScriptParams BuildFreezeParams(PropertySearchMatch match, string literal)
        => new()
        {
            // Prefer the defining class — that's where the property is actually
            // declared. Note what that does and does NOT buy: the OFFSET is valid on
            // every subclass, but the class NAME alone, as an exact-name pool, reaches
            // only the declaring class's own instances. The script sets the helper's
            // `derived` scope, so an inherited field ("Actor") is held on every
            // subclass, the pawn included. (`[FREEZESCOPE-2026-08-18]`)
            //
            // Shared with FreezeValueDialog so the class the user is TOLD about and
            // the class the script is KEYED on cannot drift apart.
            ClassName      = FreezeScriptGenerator.HeldClassName(
                                 match.ClassName, match.DefiningClassName),
            PropertyName   = match.PropName,
            PropertyOffset = match.PropOffset,
            UeTypeName     = match.PropType,
            PropertySize   = match.PropSize,
            // The FBoolProperty bit mask must reach the generator too: without it a
            // packed `uint8 bFoo:1` is frozen by stamping the whole byte — wiping
            // up to 7 sibling bools and, unless the mask is 0x01, never setting the
            // intended one.
            BoolFieldMask  = match.BoolFieldMask,
            BoolNative     = match.BoolNative,
            ValueLiteral   = literal,
        };

    // ── Force field (Solide) — hold a discovered field across live instances ──

    /// <summary>Whether the per-row Force actions are exposed. Gated behind the
    /// shared Experimental toggle (like SeeThrough) — these are combat-affecting
    /// live writes across a class's instances. When off the context submenu hides.</summary>
    public bool ForceEnabled => _experimentalGate?.IsEnabled ?? false;

    /// <summary>Whether to show the Force submenu at all: the experimental gate AND a
    /// selected row that can actually be forced. Both halves are needed and neither can
    /// carry the other — the gate alone would leave the submenu open with nothing usable in
    /// it, and the row alone would bypass the experimental gate.</summary>
    public bool ForceMenuVisible => ForceEnabled && (SelectedResult?.CanForceAny ?? false);

    partial void OnSelectedResultChanged(PropertySearchMatch? value)
        => OnPropertyChanged(nameof(ForceMenuVisible));

    private void OnExperimentalGateChanged(object? sender, EventArgs e)
    {
        // [EXPOFF-TEARDOWN] Turning the features off hides the Force submenu but releases no hold: the forced-fields
        // strip stays, whatever the gate, with its own remove and Clear all. It lists the holds as last read -- at a
        // connect, when the panel attaches, after its own actions -- so a hold made elsewhere since shows at the next
        // of those. (The Teleport Stealth card releases its own meter hold, holding or armed for an instance to spawn,
        // whose card does hide; one the card could not claim, as when the connect found no pawn to match it to, is left
        // to this strip.)
        OnPropertyChanged(nameof(ForceEnabled));
        OnPropertyChanged(nameof(ForceMenuVisible));
    }

    /// <summary>Active force-field holds (from get_forced_fields) — the "N held"
    /// honesty list shown at the panel bottom.</summary>
    public ObservableCollection<ForcedFieldInfo> ForcedFields { get; } = new();

    [ObservableProperty] private bool _hasForcedFields;

    /// <summary>View-injected numeric-value prompt (keeps the VM dialog-free / testable).
    /// <para>
    /// Three outcomes, not two: a literal the dialog accepted but the caller could not
    /// convert must come back as an error, distinguishable from the user pressing Cancel,
    /// or Force silently does nothing.
    /// </para></summary>
    public Func<PropertySearchMatch, Task<ForceValuePromptResult>>? ForceValuePrompt { get; set; }

    /// <summary>View-injected confirm for the higher-risk "Force → null" (nulling a
    /// live object pointer the game may later dereference). Returns true to proceed.</summary>
    public Func<PropertySearchMatch, Task<bool>>? ForceNullConfirm { get; set; }

    [RelayCommand]
    private Task ForceBoolOn(PropertySearchMatch? m) => ApplyForceAsync(m, "bool", on: true);

    [RelayCommand]
    private Task ForceBoolOff(PropertySearchMatch? m) => ApplyForceAsync(m, "bool", on: false);

    [RelayCommand]
    private async Task ForceNull(PropertySearchMatch? m)
    {
        if (m == null || RefuseNested(m)) return;
        if (ForceNullConfirm != null && !await ForceNullConfirm(m)) return;
        await ApplyForceAsync(m, "object_null");
    }

    [RelayCommand]
    private async Task ForceNumeric(PropertySearchMatch? m)
    {
        if (m == null || RefuseNested(m)) return;
        if (ForceValuePrompt == null) { StatusText = "Force value prompt not wired"; return; }
        ForceValuePromptResult r;
        try { r = await ForceValuePrompt(m); }
        catch (Exception ex) { StatusText = $"Force dialog error: {ex.Message}"; return; }
        if (r.Cancelled) return;                       // user pressed Cancel — say nothing
        if (r.Error != null)                           // ...but a REJECTED value must be reported
        {
            StatusText = $"Force {m.PropName}: {r.Error}";
            return;
        }
        await ApplyForceAsync(m, "numeric", value: r.Value);
    }

    /// <summary>[LEAD-PROPSEARCH-TOPTIONAL-LEAVES] A nested (deep) row hides Copy Offset, Freeze and Force; the commands
    /// refuse it as well, so no route copies an element's offset as a class's, writes at its offset -- inside a
    /// TOptional&lt;FStruct&gt;, the optional's storage whether or not it is set -- or arms a hold on its dotted name.</summary>
    private bool RefuseNested(PropertySearchMatch m)
    {
        if (m.ShowScalarActions) return false;
        StatusText = m.NestedActionRefusedText;
        return true;
    }

    /// <summary>Force <paramref name="m"/>'s field to a value and hold it
    /// (DLL force_field), keyed on <see cref="PropertySearchMatch.ClassName"/>.
    /// <para>
    /// That name is the DEFINING class — <c>Aura.cpp</c> sets
    /// <c>match.className = definingName</c> so dedup can collapse the inheritors into
    /// one row rather than listing thousands of near-identical ones. The DLL therefore
    /// holds the field across the defining class <b>and every subclass of it</b>
    /// (<c>Aura::FindInstancesDerivedFrom</c>), which is what the row's own
    /// "inherited by N" badge already claims.
    /// </para>
    /// <para>
    /// The pool is capped (<c>SOLIDE_MAX_INSTANCES</c>), and a broad base class reaches
    /// it easily — so <c>Truncated</c> is not a rare edge case here and the status line
    /// must keep saying it out loud.
    /// </para></summary>
    private async Task ApplyForceAsync(PropertySearchMatch? m, string kind, double value = 0, bool on = false)
    {
        if (m == null || RefuseNested(m) || string.IsNullOrEmpty(m.ClassName) || string.IsNullOrEmpty(m.PropName)) return;
        try
        {
            var r = await _dump.ForceFieldAsync(m.ClassName, m.PropName, kind, value, on);
            if (r.Code < 0)
                StatusText = $"Force {m.PropName}: DLL error {r.Code}.";
            else if (r.Held == 0)
                // "nothing held" would be wrong, and wrong in the dangerous direction.
                // Solide::AddForce only DISCARDS a job when the field resolved on at
                // least one instance and was type-refused everywhere — that path
                // returns a negative code and is handled above. Reaching here with
                // code 0 means the job was KEPT and the re-assert worker was STARTED,
                // so the hold is armed and begins writing into the game the moment a
                // matching instance spawns. Telling the user it did nothing, while the
                // "Forced fields (N held)" strip below simultaneously lists it, would make
                // two surfaces disagree.
                StatusText = $"⏳ Force {m.PropName} = ARMED but holding nothing yet — no live instance of "
                           + $"{m.ClassName} or any subclass exists right now. It will apply automatically "
                           + $"as soon as one spawns; use \"Forced fields\" below to release it."
                           // [LISTINSTANCES-KEEPS-TEMPLATES] ...unless only templates of the class exist, which
                           // a spawn may never follow (a GameplayEffect's component subobjects).
                           + Helpers.ForceText.TemplatesOnlySuffix(m.ClassName, r.TemplatesSkipped);
            else
            {
                var what = kind == "bool" ? (on ? "ON" : "OFF")
                         : kind == "object_null" ? "null"
                         : value.ToString(System.Globalization.CultureInfo.InvariantCulture);
                // A capped pool makes Held a floor, not a total. Say so — otherwise
                // "on 256 instance(s)" reads as "all of them" when it means "the first
                // 256 we walked, in ascending GObjects order, and there are more".
                StatusText = r.Truncated
                    ? $"✓ Holding {m.ClassName}::{m.PropName} = {what} on {r.Held} instance(s) — cap reached, more exist unheld."
                    : $"✓ Holding {m.ClassName}::{m.PropName} = {what} on {r.Held} instance(s).";
            }
            await RefreshForcedFieldsAsync();
        }
        catch (Exception ex)
        {
            StatusText = $"Force {m.PropName} failed: {ex.Message}";
            _log.Error($"PropertySearch Force({m.PropName}) failed", ex);
        }
    }

    /// <summary>Re-read the active holds from the DLL into <see cref="ForcedFields"/>.</summary>
    public async Task RefreshForcedFieldsAsync()
    {
        try
        {
            var fields = await _dump.GetForcedFieldsAsync();
            ForcedFields.Clear();
            foreach (var f in fields) ForcedFields.Add(f);
            HasForcedFields = ForcedFields.Count > 0;
        }
        catch (Exception ex)
        {
            _log.Error("PropertySearch RefreshForcedFields failed", ex);
        }
    }

    [RelayCommand]
    private async Task RemoveForcedField(ForcedFieldInfo? f)
    {
        if (f == null) return;
        try
        {
            await _dump.ResetFieldAsync(f.ClassName, f.FieldName);
            StatusText = $"Released {f.ClassName}::{f.FieldName}.";
            await RefreshForcedFieldsAsync();
        }
        catch (Exception ex)
        {
            StatusText = $"Release failed: {ex.Message}";
            _log.Error("PropertySearch RemoveForcedField failed", ex);
        }
    }

    [RelayCommand]
    private async Task ClearAllForcedFields()
    {
        try
        {
            await _dump.ResetAllFieldsAsync();
            StatusText = "Released all forced fields.";
            await RefreshForcedFieldsAsync();
        }
        catch (Exception ex)
        {
            StatusText = $"Release-all failed: {ex.Message}";
            _log.Error("PropertySearch ClearAllForcedFields failed", ex);
        }
    }

    [RelayCommand]
    private async Task SearchAsync()
    {
        var trimmedQuery = (SearchQuery ?? "").Trim();
        // Parse comma-separated type filter; whitespace-only entries dropped.
        var types = (TypeFilter ?? "")
            .Split(',', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries);

        // DLL requires at least one constraint — name OR type.
        if (string.IsNullOrEmpty(trimmedQuery) && types.Length == 0)
        {
            StatusText = "Enter a property name or type filter";
            return;
        }

        // [PROPSEARCH-FREEZE-STALE-AOBMAKER] Fresh rows are where Freeze appears, so the plugin is asked again now.
        // Not awaited: with Cheat Engine absent the connect waits up to 2 s, and the search must not.
        _ = RefreshAobMakerAvailabilityAsync();

        try
        {
            ClearError();
            IsSearching = true;
            StatusText = "Searching...";

            // The search is sent with these values and its status line reads them, not the controls, which stay
            // editable while the search runs.
            int capSent = PropertySearchCap;
            bool gameOnlySent = GameClassesOnly;
            bool deepSent = DeepSearch;
            var result = await _dump.SearchPropertiesAsync(
                trimmedQuery,
                types: types.Length > 0 ? types : null,
                gameOnly: gameOnlySent,
                deep: deepSent,
                limit: capSent);

            // Cache the full set so the client-side ResultFilter can refine
            // without another DLL roundtrip.
            _allResults = new List<PropertySearchMatch>(result.Results);
            // Build the class histogram over the FULL result, then filter.
            //
            // countsPartial is NOT optional here. The picker presents its per-class hit
            // counts as a class census of the result, and further down the
            // SAME method reads the very same flags to print its own cap warning — so
            // omitting it would leave the panel warning "this list is capped" in one place
            // while the picker beside it implied a complete tally. (ValueSearchViewModel
            // passes it the same way.)
            ClassFilter.Rebuild(_allResults.Select(m => m.ClassName),
                                countsPartial: result.Truncated || result.Aborted);
            ApplyResultFilter();

            var typeSuffix = types.Length > 0 ? $" [types: {string.Join(",", types)}]" : "";
            var deepSuffix = deepSent ? " [deep]" : "";
            // The cap/abort suffix matters: without it a capped search reads as a
            // completed sweep, the user filters these rows client-side, finds nothing,
            // and concludes the field does not exist. The DLL reports what it actually
            // walked, so the counts agree with the suffix. (Built here rather than in
            // en.axaml to match the existing StatusText line it extends — every other
            // clause of this same sentence is VM-composed, and Res.Get returns "" with no
            // Application, which would make exactly this text untestable headless.)
            //
            // "Raise Max" is offered ONLY while the cap can actually go higher: at the
            // ceiling it would point at a lever with nowhere to go, so the advice there is
            // to narrow. [PROPSEARCHCAP-2026-08-19]
            string advice = "narrow it with a longer property name or a Type filter";
            if (!gameOnlySent)
                advice += ", or tick \"Game classes only\" to skip engine classes";
            advice += PartialResultNotice.RaiseMaxClause(capSent, Constants.MaxSearchCap);
            var capSuffix = result.Aborted
                ? PartialResultNotice.Cancelled()
                : result.Truncated
                    ? PartialResultNotice.RowCap(result.Total, "matches", advice)
                    : "";
            StatusText = $"Found {result.Total} properties in {result.ScannedClasses:N0} classes (scanned {result.ScannedObjects:N0} objects){deepSuffix}{capSuffix}";
            _log.Info($"SearchProperties: '{trimmedQuery}'{typeSuffix} -> {result.Total} results (classes={result.ScannedClasses}, objects={result.ScannedObjects})");
        }
        catch (Exception ex)
        {
            SetError(ex);
            StatusText = "Search failed";
            _log.Error($"SearchProperties failed for '{SearchQuery}'", ex);
        }
        finally
        {
            IsSearching = false;
        }
    }

    /// <summary>
    /// Debounced — refilter the locally-cached _allResults whenever the
    /// user types in the client-side filter. Avoids per-keystroke
    /// rebuilding of the ObservableCollection on large result sets.
    /// </summary>
    partial void OnResultFilterChanged(string value)
    {
        if (_disposed) return;
        _resultFilterDebounce?.Dispose();
        _resultFilterDebounce = new System.Threading.Timer(
            _ => Avalonia.Threading.Dispatcher.UIThread.Post(ApplyResultFilter),
            null, 150, Timeout.Infinite);
        // Remember keywords that produce matches (client-side count is synchronous
        // after the debounced ApplyResultFilter — 700 ms memory delay > 150 ms filter).
        _resultFilterMemory.Schedule(value);
    }

    /// <summary>
    /// Rebuild Results from _allResults, applying ResultFilter with <b>space = AND</b>
    /// (term-level AND, field-level OR) across Class / Property / Type / Super / Preview
    /// via <see cref="ObjectTreeFilter.MatchesAllTerms(string[], string?[])"/> — the shared
    /// keyword-box semantics. Called on every search completion AND on each filter change.
    /// Internal so the AND behaviour has a deterministic unit test (no debounce).
    /// </summary>
    internal void ApplyResultFilter()
    {
        var terms = ObjectTreeFilter.SplitTerms(ResultFilter);

        int hiddenByClass = 0;
        var rows = new List<PropertySearchMatch>();
        foreach (var m in _allResults)
        {
            // space = AND: every term must match at least one visible column.
            if (terms.Length > 0 &&
                !ObjectTreeFilter.MatchesAllTerms(terms, m.ClassName, m.PropName, m.PropType, m.SuperName, m.Preview))
                continue;
            // Class-noise exclusion last, so the count reflects rows that would
            // otherwise be visible.
            if (ClassFilter.IsExcluded(m.ClassName)) { hiddenByClass++; continue; }
            rows.Add(m);
        }
        // Detach before rebuilding the selection-bound list; unchanged rows are not rebuilt.
        ResultsView.Update(Results, rows, () => SelectedResult = null, ResultFilter);
        ClassFilterNote = hiddenByClass > 0 ? $"{hiddenByClass} hidden by class filter" : "";
    }

    [RelayCommand]
    private void FindInstances(PropertySearchMatch? match)
    {
        if (match == null) return;
        NavigateToInstanceFinder?.Invoke(match.ClassName);
    }

    [RelayCommand]
    private void OpenInWalker(PropertySearchMatch? match)
    {
        if (match == null || string.IsNullOrEmpty(match.ClassAddr)) return;
        NavigateToLiveWalker?.Invoke(match.ClassAddr);
    }

    [RelayCommand]
    private void PivotThis(PropertySearchMatch? match)
    {
        match ??= SelectedResult;
        if (match == null || string.IsNullOrEmpty(match.ClassName)) return;
        NavigateToPivot?.Invoke(match.ClassName, match.PropName, match.PropOffset);
    }

    /// <summary>
    /// Copy the matched property's offset.
    ///
    /// <para>Routed through <see cref="IPlatformService.CopyToClipboardAsync"/> and
    /// awaited, never reaching into the window's clipboard from the ViewModel nor
    /// fire-and-forgetting the write: a clipboard that refuses it is logged, not lost
    /// in an unobserved faulted task ([PASTECRASH-2026-08-18]).</para>
    /// </summary>
    [RelayCommand]
    private async Task CopyOffsetAsync(PropertySearchMatch? match)
    {
        if (match == null || RefuseNested(match)) return;
        if (_platform is null || !await _platform.CopyToClipboardAsync(match.OffsetHex))
            _log.Warn($"Copy Offset did nothing — the clipboard refused the write ({match.OffsetHex}).");
    }

    /// <summary>
    /// "Find functions using this field" — static Kismet-bytecode xref for
    /// the matched property's FProperty*. Opens the shared self-contained
    /// dialog (no tab impact).
    /// </summary>
    [RelayCommand]
    private async Task FindFieldXrefsAsync(PropertySearchMatch? match)
    {
        match ??= SelectedResult;
        if (match == null || string.IsNullOrEmpty(match.FieldAddr)) return;
        try
        {
            await Views.PropertyXrefDialog.ShowForFieldAsync(
                match.PropName, match.PropType, match.FieldAddr, _dump, _platform);
        }
        catch (Exception ex)
        {
            _log.Error($"FindFieldXrefs failed for {match.PropName}", ex);
        }
    }

    // Find Funcs is the EXPENSIVE direction — each call is a full game-wide
    // bytecode sweep — so warn past a low row count and update progress per row.
    private CancellationTokenSource? _xrefBatchCts;

    /// <summary>
    /// Batch "Find Funcs": run find_property_xrefs for the selected rows (or all
    /// results if none selected) and write a compact "N · func1, func2" summary
    /// into each match's inline <see cref="PropertySearchMatch.XrefInfo"/> cell.
    /// Cancellable. Nested (deep) rows carry a leaf FieldAddr, so they're included.
    /// </summary>
    [RelayCommand]
    private async Task BatchFindFuncsAsync(IList<PropertySearchMatch>? selected)
    {
        var targets = ((selected != null && selected.Count > 0) ? selected : (IList<PropertySearchMatch>)Results)
            .Where(m => !string.IsNullOrEmpty(m.FieldAddr))
            .GroupBy(m => m.FieldAddr).Select(g => g.ToList()).ToList();   // the values of an array are rows of one property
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
                // but NOT a row whose previous sweep hit the deadline: re-running that
                // one can still find something, so treating it as done would make the
                // partial answer permanent.
                if (rows.Find(m => !string.IsNullOrEmpty(m.XrefInfo) && !XrefFormat.IsPartialCell(m.XrefInfo)) is { } known)
                { rows.ForEach(m => m.XrefInfo = known.XrefInfo); cached++; continue; }
                try
                {
                    var res = await _dump.FindPropertyXrefsAsync(rows[0].FieldAddr, true, 200, ct);
                    // res.Scan.DeadlineHit is the whole reason this isn't just res.Xrefs:
                    // the DLL latches it on a real 30 s budget, and a timed-out sweep
                    // written as a bare "0" reads as "no function touches this field, so
                    // freezing it is safe".
                    bool deadline = res.Scan?.DeadlineHit ?? false;
                    bool capped = res.Scan?.CapHit ?? false;   // [W3-XREF-CAP] its own cause, never the deadline's
                    var info = XrefFormat.FunctionsSummary(res.Xrefs, deadline, capped);
                    rows.ForEach(m => m.XrefInfo = info);
                    if (res.Xrefs.Count > 0) withFuncs++;
                    if (deadline) partial++;
                    if (capped) { cappedRows++; xrefCap = res.Scan!.Cap; }
                }
                catch (OperationCanceledException) { throw; }
                catch (Exception ex)
                {
                    rows.ForEach(m => m.XrefInfo = XrefFormat.FailedCell);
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
        catch (Exception ex)   // incl. a bare disconnect-OCE (token NOT cancelled)
        {
            _log.Error("Batch Find Funcs failed", ex);
            if (OnPanel()) StatusText = $"Find Funcs failed at {done}/{targets.Count}.";
        }
        finally { IsXrefBatchRunning = false; }
    }

    /// <summary>Cancel an in-flight batch Find Funcs run.</summary>
    [RelayCommand]
    private void CancelXrefBatch() => _xrefBatchCts?.Cancel();

    public void Dispose()
    {
        if (_disposed) return;
        _disposed = true;
        if (_experimentalGate != null)
            _experimentalGate.Changed -= OnExperimentalGateChanged;
        _aobStatus.PropertyChanged -= OnSharedAobMakerChanged;
        _xrefBatchCts?.Cancel();
        _xrefBatchCts?.Dispose();
        _resultFilterDebounce?.Dispose();
        _resultFilterDebounce = null;
        _resultFilterMemory.Dispose();
        GC.SuppressFinalize(this);
    }
}
