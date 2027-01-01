using System.Collections.ObjectModel;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using UE5DumpUI.Core;
using UE5DumpUI.Helpers;
using UE5DumpUI.Models;

namespace UE5DumpUI.ViewModels;

/// <summary>
/// ViewModel for the Console panel — surface every UFUNCTION(exec)
/// reachable in the target game and provide a one-click invoke flow.
///
/// Why this exists: many games ship debug / cheat entry points marked
/// with the UE <c>exec</c> specifier (FUNC_Exec = 0x00000200). The cooker
/// preserves these in Shipping builds (often inside UCheatManager
/// subclasses), so the developer's own `fly`, `ghost`, `god`,
/// `setspeed` etc. remain reachable at runtime. Discovering and
/// invoking them sidesteps the entire "find UFunction → build
/// ParamBuffer → invoke" workflow — the game author has already
/// curated the cheat surface for us.
///
/// Load uses the existing <c>list_all_functions</c> pipe command (same
/// payload as Interesting Funcs) and filters client-side to entries
/// with <see cref="AllFunctionEntry.IsExec"/> == true. GameOnly defaults
/// to <b>false</b> because UCheatManager and many engine-side exec
/// classes live in /Script/Engine; filtering them out by default would
/// hide most hits.
///
/// Run uses the existing <see cref="IDumpService.InvokeFunctionAsync"/>
/// path with classname-only resolution (the DLL takes a live object of the
/// class or a subclass, else its default object). Works without a ParamBuffer for no-arg exec commands —
/// the common case. For exec commands with parameters, the Run path
/// raises <see cref="RequestParameterInvoke"/> so MainWindow can open
/// the standard InvokeParamDialog flow.
/// </summary>
public partial class ConsoleViewModel : ViewModelBase
{
    private readonly IDumpService _dump;
    private readonly ILoggingService _log;

    /// <summary>Full unfiltered list of exec UFunctions returned by the
    /// most recent Load. Filter operates against this and rebuilds
    /// <see cref="Results"/>.</summary>
    private List<AllFunctionEntry> _allExec = new();

    /// <summary>
    /// Sticky-instance cache: className → last successfully-resolved
    /// non-CDO instance address (hex string).
    ///
    /// Why: many exec commands are <b>stateful per-instance</b> —
    /// <c>UCheatManager::ToggleDebugCamera</c> flips its own
    /// <c>DebugCameraControllerRef</c> member (null → Enable, set →
    /// Disable); <c>god</c>/<c>slomo</c>/set-then-reset commands mutate
    /// the owning object. Such commands MUST land on the <b>same</b>
    /// UObject on every invoke. Plain classname resolution (the DLL's
    /// <c>Aura::ResolveUserInstance</c>) re-scans GObjects each call — but the
    /// very first invoke can mutate the object graph (e.g. EnableDebugCamera
    /// spawns an <c>ADebugCameraController</c> with a CheatManager of its own),
    /// and objects of the class spawned or destroyed between runs can change
    /// which one a fresh scan meets first. A stateful toggle that lands on a
    /// <i>different</i> instance silently re-runs Enable instead of Disable.
    /// The classic symptom is "Debug Camera turns on but won't turn off" (the
    /// resolver now ranks the Debug Camera's own objects last, but the pin
    /// still guards the rest).
    ///
    /// Fix: pin the address the DLL actually used (echoed back as
    /// <c>instance_addr</c>) per class and reuse it on the next invoke of
    /// any exec on that class -- except a pick
    /// <see cref="Helpers.InvokePickText.IsPinnable"/> declines. Cleared on <see cref="LoadAsync"/> (a
    /// re-discover is treated as a fresh session — e.g. after reconnecting
    /// to a different game process) and self-heals on invoke failure
    /// (stale pin → drop + re-resolve, see <see cref="RunEntryAsync"/>).
    ///
    /// [LEAD-CONSOLE-PIN-EXPECT-CLASS] A pin keeps the class the DLL read at the address too, and a pinned invoke
    /// sends it as <c>expect_class_addr</c>: the DLL finds the function by name on whatever object is there, so an
    /// object freed and its memory reused by another class with a same-named function would run that one. The DLL's
    /// refusal throws, and the stale-pin re-resolve below takes it. A same-class reuse still passes.
    /// </summary>
    private readonly Dictionary<string, Pin> _stickyInstance =
        new(StringComparer.Ordinal);

    /// <summary>A pinned instance: its address, and the class read there (empty from a DLL that does not send it).</summary>
    private readonly record struct Pin(string Addr, string ClassAddr);

    /// <summary>Cap on history entries — keeps the tail readable + the
    /// AOT-trimmed binary's ObservableCollection bounded. Old entries
    /// drop off the front when this is exceeded.</summary>
    private const int MaxHistoryEntries = 20;

    [ObservableProperty] private bool   _gameOnly = false;     // exec funcs often engine-side
    [ObservableProperty] private string _filterText = "";
    [ObservableProperty] private bool   _isLoading;
    [ObservableProperty] private bool   _isRunning;
    [ObservableProperty] private string _statusText =
        "Click Load to discover UFUNCTION(exec) commands in this game.";
    [ObservableProperty] private ObservableCollection<AllFunctionEntry> _results = new();
    /// <summary>Keeps the Results grid's selection and scroll position across filter edits
    /// [KEYWORD-BOX-VIEW-KEEP]; the panel attaches the grid to it.</summary>
    public FilterViewKeeper ResultsView { get; } = new();
    [ObservableProperty] private AllFunctionEntry? _selectedResult;
    [ObservableProperty] private ObservableCollection<ConsoleHistoryEntry> _history = new();
    [ObservableProperty] private string _commandInput = "";

    // ── Debug Camera state-aware helper ────────────────────────────────
    // ToggleDebugCamera is a stateful toggle: it flips its CheatManager's
    // DebugCameraControllerRef (null → Enable, set → Disable). Blind Run
    // can't tell which direction it will go, so "turn it off" is
    // unreliable. These surface the live state (read from that very
    // member) and offer deterministic Force On / Force Off.

    /// <summary>True when the loaded exec list contains a
    /// <c>ToggleDebugCamera</c> command — drives visibility of the Debug
    /// Camera control row in the panel.</summary>
    [ObservableProperty] private bool _hasDebugCameraToggle;

    /// <summary>Live Debug Camera state for the badge: "ON" / "OFF" /
    /// "Unknown". Read from the CheatManager's DebugCameraControllerRef.</summary>
    [ObservableProperty] private string _debugCameraState = "Unknown";

    /// <summary>Badge foreground colour (hex string → IBrush via Avalonia's
    /// built-in converter, same pattern as ConsoleHistoryEntry.BadgeColor).</summary>
    [ObservableProperty] private string _debugCameraBadgeColor = "#888888";

    /// <summary>True while a Debug Camera probe / force is in flight —
    /// disables the row's buttons to prevent overlapping toggles.</summary>
    [ObservableProperty] private bool _isDebugCameraBusy;

    /// <summary>The discovered ToggleDebugCamera exec entry (class + func),
    /// captured at Load. Null when the game ships no such command.</summary>
    private AllFunctionEntry? _debugCamEntry;

    /// <summary>[CONSOLE-ROWRUN-SELECTED] A Debug Camera Force is in flight. Not <see cref="IsDebugCameraBusy"/>, which
    /// a state query sets too, and a query toggles nothing.</summary>
    private bool _forcingDebugCamera;

    /// <summary>
    /// Raised when the user activates an exec command that has parameters
    /// (NumParms &gt; 0). MainWindow handler fetches full FunctionInfoModel
    /// via walk_functions then opens InvokeParamDialog so the user can
    /// supply values. No-arg exec commands run directly via
    /// <see cref="IDumpService.InvokeFunctionAsync"/> and don't fire this
    /// event.
    ///
    /// Payload is (className, funcName, classAddr, classPath). The address rides along
    /// because <c>list_all_functions</c> already supplies it per row; re-deriving
    /// it from <c>list_classes</c>, which returns a CAPPED page, would fail every
    /// exec on a class past the cap with "Class X not found".
    /// </summary>
    public event Action<string, string, string, string>? RequestParameterInvoke;

    /// <summary>Per-row "Live" action — same contract as Interesting
    /// Funcs. MainWindow looks for a live object of the class or a subclass → LiveWalker
    /// → ClassStruct fallback.</summary>
    public event Action<string, string>? NavigateToFunction;

    /// <summary>Per-row "AA(B)" action — same contract as Interesting
    /// Funcs. MainWindow handler fetches params + opens InvokeParamDialog
    /// in CopyBakedScript mode. Carries the row's class address for the
    /// same reason as <see cref="RequestParameterInvoke"/>.</summary>
    public event Action<string, string, string>? RequestCopyBakedScript;

    /// <summary>"Copy CE Script" on the Debug Camera row — MainWindow builds
    /// the [ENABLE]/[DISABLE] Debug Camera memory-record script via
    /// <see cref="Services.DebugCameraScriptGenerator"/> and ships it to
    /// AOBMaker / clipboard. No args: the script is self-contained.</summary>
    public event Action? RequestDebugCameraCeScript;

    /// <summary>Per-session remembered filter keywords (LRU) surfaced as the
    /// filter box's AutoCompleteBox suggestions — see <see cref="KeywordSearchMemory"/>.</summary>
    private readonly KeywordSearchMemory _filterMemory;
    public ObservableCollection<string> FilterHistory => _filterMemory.History;

    public ConsoleViewModel(IDumpService dump, ILoggingService log)
    {
        _dump = dump;
        _log = log;
        _filterMemory = new KeywordSearchMemory(() => (FilterText, Results.Count > 0));
    }

    /// <summary>Drop exec discovery + the pinned per-class live instance addresses so
    /// a reconnect never invokes against the previous game's instances or shows its
    /// rows/history. Client-side only. LoadAsync already clears
    /// <c>_stickyInstance</c> on a re-discover; this covers the disconnect gap.</summary>
    public void ClearOnDisconnect()
    {
        _session++;
        _allExec = new List<AllFunctionEntry>();
        SelectedResult = null;
        Results.Clear();
        History.Clear();
        _stickyInstance.Clear();     // live per-class instance addresses — process-scoped
        _debugCamEntry = null;
        HasDebugCameraToggle = false;
        SetDebugCameraState(null);
        StatusText = "Click Load to discover UFUNCTION(exec) commands in this game.";
    }

    partial void OnFilterTextChanged(string value)
    {
        ApplyFilter();
        _filterMemory.Schedule(value);
    }

    /// <summary>
    /// When the user selects a row, refresh the
    /// <see cref="ShowCheatManagerHint"/> binding so the CheatManager
    /// warning footer toggles per-selection. Single notification —
    /// the flag is computed on demand from <see cref="SelectedResult"/>
    /// to keep this side-effect-free.
    /// </summary>
    partial void OnSelectedResultChanged(AllFunctionEntry? value)
        => OnPropertyChanged(nameof(ShowCheatManagerHint));

    /// <summary>
    /// True when the currently-selected exec likely belongs to a
    /// CheatManager class (the engine's UCheatManager or a game-defined
    /// subclass). On Shipping there is usually no live instance, so the
    /// invoke lands on the CDO and does nothing. The panel shows the footer
    /// warning while this is true; its wording lives in en.axaml
    /// (<c>str.Con.CheatManagerHint</c>) and is bound there directly,
    /// so the VM carries only the decision, not the text.
    ///
    /// Detection is a cheap class-name / super-name substring match
    /// against "CheatManager"; catches the canonical engine class +
    /// the typical game-defined subclasses
    /// (<c>MyGameCheatManager</c>, <c>BP_CheatManager_C</c>) without
    /// needing a full super-chain walk. It cannot tell the build
    /// configuration, so it also fires on Development builds, where an
    /// instance exists and the commands work — the wording is phrased as a
    /// Shipping caveat for that reason. Why there is no instance, and how
    /// to tell it from a hook on the wrong slot, is the UCheatManager entry
    /// in docs/lessons-learned.md.
    /// </summary>
    public bool ShowCheatManagerHint
        => SelectedResult is not null && IsLikelyUCheatManagerExec(SelectedResult);

    /// <summary>
    /// True when <paramref name="entry"/>'s class or immediate super
    /// name contains the substring "CheatManager" (case-insensitive).
    /// Catches the engine class, game-defined subclasses, and BPGCs.
    /// Public + static for direct test coverage so the heuristic stays
    /// regression-proof without needing a VM lifecycle.
    /// </summary>
    public static bool IsLikelyUCheatManagerExec(AllFunctionEntry entry)
    {
        if (entry is null) return false;
        const string needle = "CheatManager";
        bool ClassMatches(string s) => !string.IsNullOrEmpty(s)
            && s.Contains(needle, StringComparison.OrdinalIgnoreCase);
        return ClassMatches(entry.ClassName) || ClassMatches(entry.SuperName);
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
            // A re-discover is a fresh-session boundary: drop any pinned
            // instances so we don't carry stale addresses across a pipe
            // reconnect to a different game process.
            _stickyInstance.Clear();
            StatusText = "Scanning all UFunctions for exec flag (FUNC_Exec=0x200)...";

            // [A4-GAMEONLY-ADVICE] Captured before the await: the advice below describes THIS scan, not the checkbox now.
            bool gameOnly = GameOnly;
            var result = await _dump.ListAllFunctionsAsync(gameOnly: gameOnly);

            var exec = await Task.Run(() =>
            {
                var list = new List<AllFunctionEntry>();
                foreach (var entry in result.Functions)
                {
                    if (entry.IsExec) list.Add(entry);
                }
                // Sort by Class then Func for deterministic UI ordering;
                // exec commands have no scoring concept (the engine flag
                // IS the curation signal).
                list.Sort((a, b) =>
                {
                    int cmp = string.Compare(a.ClassName, b.ClassName,
                                              StringComparison.Ordinal);
                    if (cmp != 0) return cmp;
                    return string.Compare(a.FuncName, b.FuncName,
                                           StringComparison.Ordinal);
                });
                return list;
            });
            if (session != _session) return;
            _allExec = exec;

            ApplyFilter();
            DetectDebugCameraToggle();

            // A capped walk cannot support a claim about the GAME, only about the page.
            // `list_all_functions` stops at its row cap, so an unqualified "No UFUNCTION(exec)
            // commands found in this game (scanned 100,000 functions…)" could come from a scan
            // that never reached the classes in question, and the user would stop looking. The
            // wording below is a claim about the SCAN whenever the scan was partial.
            var capSuffix = result.Aborted
                ? PartialResultNotice.Cancelled("scan")
                : result.Truncated
                    ? PartialResultNotice.RowCap(result.Limit, "functions",
                          // [A4-GAMEONLY-ADVICE] By this panel's label, and never a lever the scan already used.
                          gameOnly ? "\"Game Only\" is already on, so the rest are the game's own classes past the cap"
                                   : "tick \"Game Only\" to skip engine classes so the cap "
                                     + "reaches further into the game's own classes")
                    : "";

            if (_allExec.Count == 0)
            {
                StatusText = result.Total <= 0
                    ? "Load returned 0 functions — pipe issue?"
                    : result.IsPartial
                        // Partial scan: say what was searched, NOT what the game has.
                        ? $"No UFUNCTION(exec) commands in the {result.Total:N0} functions "
                          + $"scanned so far (from {result.ClassesWithFunctions:N0} classes) — "
                          + $"this scan did not finish, so it is not evidence the game has "
                          + $"none.{capSuffix}"
                        : $"No UFUNCTION(exec) commands found in this game "
                          + $"(scanned {result.Total:N0} functions from "
                          + $"{result.ClassesWithFunctions:N0} classes). The cooker "
                          + $"may have stripped them, or the game doesn't use "
                          + $"this pattern.";
            }
            else
            {
                StatusText = $"{_allExec.Count} exec commands discovered " +
                             $"({result.ScannedClasses:N0} classes scanned, " +
                             $"{result.Total:N0} total UFunctions).{capSuffix}";
            }

            _log.Info($"Console.Load: exec={_allExec.Count} of total={result.Total} " +
                      $"(gameOnly={GameOnly}, scanned={result.ScannedObjects:N0} objects, " +
                      $"truncated={result.Truncated}, aborted={result.Aborted})");
        }
        catch (Exception ex) when (session != _session)
        {
            _log.Info($"A load ended after its game did: {ex.Message}");
        }
        catch (Exception ex)
        {
            SetError(ex);
            StatusText = "Load failed";
            _log.Error("Console.Load failed", ex);
        }
        finally
        {
            IsLoading = false;
        }
    }

    /// <summary>
    /// Rebuild <see cref="Results"/> from <see cref="_allExec"/> applying
    /// the keyword filter (space = AND). Order is preserved from the pre-sorted
    /// underlying list.
    /// </summary>
    private void ApplyFilter()
    {
        // Space-separated terms are ANDed (each must hit FuncName or ClassName),
        // so "add money" narrows to entries matching both — the shared Object Tree
        // filter semantics.
        var terms = ObjectTreeFilter.SplitTerms(FilterText);

        var rows = new List<AllFunctionEntry>();
        foreach (var entry in _allExec)
        {
            if (terms.Length > 0 &&
                !ObjectTreeFilter.MatchesAllTerms(terms, entry.FuncName, entry.ClassName))
            {
                continue;
            }
            rows.Add(entry);
        }
        // Detach before rebuilding the selection-bound list; unchanged rows are not rebuilt.
        ResultsView.Update(Results, rows, () => SelectedResult = null, FilterText);
    }

    [RelayCommand]
    private void ClearFilter()
    {
        _filterMemory.Flush();   // commit a just-typed keyword before clearing the box
        FilterText = "";
    }

    /// <summary>
    /// Run the currently selected exec command. No-arg commands invoke
    /// directly via <see cref="IDumpService.InvokeFunctionAsync"/>;
    /// commands with parameters raise <see cref="RequestParameterInvoke"/>
    /// so MainWindow can open the InvokeParamDialog flow.
    /// </summary>
    [RelayCommand]
    private async Task RunSelectedAsync()
    {
        var row = SelectedResult;
        if (row == null)
        {
            StatusText = "Pick an exec command from the list first.";
            return;
        }
        await RunEntryAsync(row);
    }

    /// <summary>[CONSOLE-ROWRUN-SELECTED] A row's own Run button runs that row. A click on a button inside a DataGrid
    /// cell does not select the row, so running the selection would run whatever row was selected before, or
    /// nothing. The selection follows a row that runs (or opens its parameter dialog), so the grid shows which one it
    /// was; a refused row leaves it on the row that is still running.</summary>
    [RelayCommand]
    private async Task RunRowAsync(AllFunctionEntry? entry)
    {
        if (entry == null) return;
        await RunEntryAsync(entry, onStart: () => SelectedResult = entry);
    }

    /// <summary>
    /// Run the command typed in the textbox. Resolves against the
    /// discovered exec list by exact funcName match (case-insensitive).
    /// If multiple classes implement the same exec name (rare but
    /// possible), takes the first hit by class-then-func sort order.
    ///
    /// This is the "type the command and press Enter" workflow,
    /// equivalent to a UE in-game console line.
    /// </summary>
    [RelayCommand]
    private async Task RunCommandTextAsync()
    {
        var raw = (CommandInput ?? "").Trim();
        if (raw.Length == 0)
        {
            StatusText = "Type a command name first (e.g. 'fly' or 'god').";
            return;
        }

        // Strip optional leading slash so users typing "/fly" still work.
        if (raw.StartsWith('/')) raw = raw.Substring(1);

        // Matching is by command name alone: inline args are not parsed. If the
        // user types "setspeed 5" we still resolve "setspeed"; when it takes
        // params, the status line says so and InvokeParamDialog opens for typed
        // params.
        var firstSpace = raw.IndexOf(' ');
        var commandName = firstSpace > 0 ? raw.Substring(0, firstSpace) : raw;
        var hasInlineArgs = firstSpace > 0;

        AllFunctionEntry? match = null;
        foreach (var entry in _allExec)
        {
            if (string.Equals(entry.FuncName, commandName,
                              StringComparison.OrdinalIgnoreCase))
            {
                match = entry;
                break;
            }
        }

        if (match == null)
        {
            StatusText = $"No exec command named '{commandName}' " +
                         $"(load the list first, or check spelling).";
            return;
        }

        if (hasInlineArgs && match.NumParms > 0)
        {
            StatusText = $"'{commandName}' takes {match.NumParms} param(s); " +
                         $"inline args not yet supported — opening param dialog.";
            RequestParameterInvoke?.Invoke(match.ClassName, match.FuncName, match.ClassAddr, match.ClassPath);
            return;
        }

        await RunEntryAsync(match);
    }

    /// <summary>
    /// Core run path — chosen entry → either direct invoke (no-arg) or
    /// param dialog (has args). Records the outcome in
    /// <see cref="History"/>. <paramref name="onStart"/> runs only when the entry does run (or opens its dialog).
    /// </summary>
    private async Task RunEntryAsync(AllFunctionEntry entry, Action? onStart = null)
    {
        if (entry.NumParms > 0)
        {
            StatusText = $"{entry.FuncName} takes {entry.NumParms} param(s) — " +
                         $"opening param dialog.";
            onStart?.Invoke();
            RequestParameterInvoke?.Invoke(entry.ClassName, entry.FuncName, entry.ClassAddr, entry.ClassPath);
            return;
        }

        // [CONSOLE-ROWRUN-SELECTED] One run at a time, whichever path started it, the Debug Camera Force included: a
        // second invoke sent while the first waits on a busy game thread can run twice, since a timed-out invoke stays
        // queued, and a Force and a ToggleDebugCamera run each queue a toggle that cancels the other. Not every button
        // that reaches here is disabled while a run is in flight, so the refusal lives here.
        if (IsRunning || _forcingDebugCamera)
        {
            StatusText = ConsoleRunText.StillRunningText(entry.FuncName);
            return;
        }
        onStart?.Invoke();

        try
        {
            ClearError();
            IsRunning = true;
            StatusText = $"Invoking {entry.ClassName}::{entry.FuncName}…";

            // Sticky instance: reuse the address the DLL last resolved for
            // this class so stateful toggles (ToggleDebugCamera, god, slomo…)
            // hit the SAME UObject on every invoke. See _stickyInstance for
            // the full "can't turn Debug Camera off" rationale.
            // [INVOKE-CLASS-PATH-2027-01-01] Per class, not per name: two loaded classes can share a short name.
            var pinKey = entry.ClassPath.Length > 0 ? entry.ClassPath : entry.ClassName;
            _stickyInstance.TryGetValue(pinKey, out var pin);
            var pinnedAddr = pin.Addr;
            bool usedPin = !string.IsNullOrEmpty(pinnedAddr);

            bool reResolved = false;
            InvokeFunctionResult result;
            try
            {
                result = await _dump.InvokeFunctionAsync(
                    funcName: entry.FuncName,
                    instanceAddr: usedPin ? pinnedAddr : null,
                    className: entry.ClassName,
                    parmsSize: 0,
                    paramsHex: null,
                    directCall: false,
                    expectClassAddr: usedPin && pin.ClassAddr.Length > 0 ? pin.ClassAddr : null,
                    classPath: entry.ClassPath);
            }
            catch (Exception ex) when (usedPin && !PipeLoss.EndsTheWork(ex))
            {
                // [CONSOLE-PIN-THROWS] A dead pin does NOT come back as a failed result, which is
                // what the retry below catches. The DLL reads the class from the
                // instance (Fern.cpp's invoke_function handler) and then the function from that class, and on
                // freed-and-reused memory the class read SUCCEEDS with a garbage pointer while the
                // lookup fails -- so the handler answers `ok:false, "Function not found"`, and
                // DumpService.CheckResponse THROWS. Without this catch the throw would skip the
                // result-code branch below, its `_stickyInstance.Remove` would never run, and the
                // command would stay broken until the user pressed Load.
                //
                // ⭐ RETRYING HERE CANNOT RUN THE COMMAND TWICE, and that is not an assumption:
                // EVERY `ok:false` in Fern.cpp's invoke_function handler is returned before the
                // dispatch begins. An `ok:false` therefore always means the
                // function was never dispatched. The queued case -- `ok:true` with result -5 -- is a
                // RESULT, not a throw, and is still excluded by `!dispatchTimedOut` below. A lost
                // connection says nothing about the dispatch, so the filter lets it through.
                _log.Info($"Console.Run: pinned invoke threw for {entry.ClassName}::{entry.FuncName} " +
                          $"(pin {pinnedAddr}) — dropping the pin and re-resolving once: {ex.Message}");
                _stickyInstance.Remove(pinKey);
                reResolved = true;
                usedPin = false;
                result = await _dump.InvokeFunctionAsync(
                    funcName: entry.FuncName,
                    instanceAddr: null,
                    className: entry.ClassName,
                    parmsSize: 0,
                    paramsHex: null,
                    directCall: false,
                    classPath: entry.ClassPath);
            }

            // A pinned address can go stale (object freed, level change, pipe
            // reconnect). If the pinned call failed, drop the pin and retry
            // once with a fresh classname resolution so a dead pin self-heals
            // instead of permanently breaking the command.
            //
            // [W3-CONSOLE-REINVOKE] EXCEPT on a dispatch timeout: the DLL leaves that request
            // QUEUED and it will still run, so a retry would run the command twice -- a stateful
            // give / spawn / teleport, twice. The pin stays too, because the queued call is on it.
            //
            // [CONSOLE-PIN-THROWS] A stale pin produces a THROWN "Function not found", not a result
            // code at all, so this branch never sees it; that case is handled where the call is
            // made, above. This branch handles a failure the DLL does report as a result.
            bool dispatchTimedOut = result.Result == Constants.InvokeDispatchTimeoutResult;
            if (!reResolved && !result.Success && usedPin && !dispatchTimedOut)
            {
                _stickyInstance.Remove(pinKey);
                reResolved = true;
                usedPin = false;
                result = await _dump.InvokeFunctionAsync(
                    funcName: entry.FuncName,
                    instanceAddr: null,
                    className: entry.ClassName,
                    parmsSize: 0,
                    paramsHex: null,
                    directCall: false,
                    classPath: entry.ClassPath);
            }

            // Remember the resolved instance so the next toggle lands on the
            // same object. The DLL echoes the address it actually used, and how it picked it: a pick or template
            // InvokePickText.IsPinnable declines re-resolves next time instead. [FINDINSTANCE-SUBSTRING-USERFACING]
            if (result.Success && !string.IsNullOrEmpty(result.InstanceAddr)
                && InvokePickText.IsPinnable(result.InstancePick, result.InstanceTemplate))
                _stickyInstance[pinKey] = new Pin(result.InstanceAddr, result.InstanceClassAddr);
            else if (usedPin && !string.IsNullOrEmpty(result.InstanceTemplate))
                _stickyInstance.Remove(pinKey);   // the pinned address now holds a template: re-resolve next time

            var resultText = result.Success
                ? (string.IsNullOrEmpty(result.Message) ? "OK" : result.Message)
                : (string.IsNullOrEmpty(result.Error)
                    ? $"Result code {result.Result}"
                    : result.Error);
            // From the FINAL result, not `dispatchTimedOut`: the self-heal retry goes through the
            // same queued dispatch and can time out too, and that queued retry needs the note just
            // as much. `dispatchTimedOut` only gates the retry. (review of 3561c93c)
            if (result.Result == Constants.InvokeDispatchTimeoutResult)
                resultText += " — still queued: it will run when the game thread is free (not re-sent)";

            AppendHistory(entry, result.Success, resultText);

            // Surface which instance the call landed on, and whether it was a
            // pinned reuse / a self-heal re-resolve, so the user can tell a
            // toggle is hitting one stable object across on/off cycles.
            var pinNote = (!string.IsNullOrEmpty(result.InstanceAddr)
                ? (reResolved ? $" (re-resolved {result.InstanceAddr})"
                   : usedPin  ? $" (pinned {result.InstanceAddr})"
                              : $" (instance {result.InstanceAddr})")
                : "") + InvokePickText.Note(result);

            StatusText = result.Success
                ? $"✓ {entry.FuncName}: {resultText}{pinNote}"
                : $"✗ {entry.FuncName}: {resultText}{pinNote}";

            _log.Info($"Console.Run: {entry.ClassName}::{entry.FuncName} → " +
                      $"success={result.Success}, code={result.Result}, " +
                      $"instance={result.InstanceAddr} ({result.InstanceName}, pick={result.InstancePick}), " +
                      $"usedPin={usedPin}, " +
                      $"reResolved={reResolved}");
        }
        catch (Exception ex)
        {
            AppendHistory(entry, success: false, ex.Message);
            SetError(ex);
            StatusText = $"✗ {entry.FuncName} failed: {ex.Message}";
            _log.Error($"Console.Run threw: {entry.ClassName}::{entry.FuncName}", ex);
        }
        finally
        {
            IsRunning = false;
        }
    }

    private void AppendHistory(AllFunctionEntry entry, bool success, string resultText)
    {
        History.Insert(0, new ConsoleHistoryEntry
        {
            When       = DateTime.Now,
            ClassName  = entry.ClassName,
            FuncName   = entry.FuncName,
            Success    = success,
            ResultText = resultText,
        });
        while (History.Count > MaxHistoryEntries)
        {
            History.RemoveAt(History.Count - 1);
        }
    }

    /// <summary>Per-row "Live" — find a live object of the class or a subclass and open it
    /// in LiveWalker; MainWindow falls back to ClassStruct when nothing of it is live.</summary>
    [RelayCommand]
    private void OpenInLiveWalker(AllFunctionEntry? row)
    {
        if (row == null) return;
        NavigateToFunction?.Invoke(row.ClassName, row.FuncName);
    }

    /// <summary>Per-row "AA(B)" — shortcut into the Copy AA Script flow,
    /// same contract as Interesting Funcs.</summary>
    [RelayCommand]
    private void CopyAaScript(AllFunctionEntry? row)
    {
        if (row == null) return;
        RequestCopyBakedScript?.Invoke(row.ClassName, row.FuncName, row.ClassAddr);
    }

    /// <summary>Re-run a history entry — looks up the same class+func in
    /// the discovered list and invokes again. If the load list has been
    /// cleared (re-launch), surfaces a hint to reload.</summary>
    [RelayCommand]
    private async Task ReplayHistoryAsync(ConsoleHistoryEntry? entry)
    {
        if (entry == null) return;
        AllFunctionEntry? match = null;
        foreach (var e in _allExec)
        {
            if (e.ClassName == entry.ClassName && e.FuncName == entry.FuncName)
            {
                match = e;
                break;
            }
        }
        if (match == null)
        {
            StatusText = $"Can't replay {entry.FuncName} — reload the list first.";
            return;
        }
        await RunEntryAsync(match);
    }

    /// <summary>Test seam — unit tests build a list of fixture
    /// AllFunctionEntry rows + a stub dump service, then call this to
    /// drive the same code path Load would after a real pipe call.
    /// Keeps tests free of the gameOnly/IsLoading state-machine
    /// concerns.</summary>
    public void SeedForTests(IEnumerable<AllFunctionEntry> entries)
    {
        var list = new List<AllFunctionEntry>();
        foreach (var e in entries)
        {
            if (e.IsExec) list.Add(e);
        }
        list.Sort((a, b) =>
        {
            int cmp = string.Compare(a.ClassName, b.ClassName,
                                      StringComparison.Ordinal);
            if (cmp != 0) return cmp;
            return string.Compare(a.FuncName, b.FuncName,
                                   StringComparison.Ordinal);
        });
        _allExec = list;
        ApplyFilter();
        DetectDebugCameraToggle();
    }

    // ──────────────────────────────────────────────────────────────────
    // Debug Camera state-aware helper
    // ──────────────────────────────────────────────────────────────────

    /// <summary>
    /// Scan the loaded exec list for a <c>ToggleDebugCamera</c> command and
    /// wire up the Debug Camera control row. Resets the badge to "Unknown"
    /// — the live state is read on demand via the ↻ / Force buttons (a Load
    /// can happen on a main menu with no live CheatManager).
    /// </summary>
    private void DetectDebugCameraToggle()
    {
        _debugCamEntry = null;
        foreach (var e in _allExec)
        {
            if (string.Equals(e.FuncName, "ToggleDebugCamera",
                              StringComparison.OrdinalIgnoreCase))
            {
                _debugCamEntry = e;
                break;
            }
        }
        HasDebugCameraToggle = _debugCamEntry != null;
        SetDebugCameraState(null);   // unknown until probed
    }

    /// <summary>Update the badge text + colour from a tri-state read
    /// (true=ON, false=OFF, null=Unknown).</summary>
    private void SetDebugCameraState(bool? on)
    {
        (DebugCameraState, DebugCameraBadgeColor) = on switch
        {
            true  => ("ON",      "#4EC9B0"),   // green — active
            false => ("OFF",     "#999999"),   // grey — inactive
            null  => ("Unknown", "#888888"),
        };
    }

    /// <summary>Map the DLL's Debug Camera result (1=on, 0=off, -1=unknown,
    /// -5=toggle queued, -6=not sent, -17=ON refused) onto the badge. A queued toggle's badge depends on its
    /// direction, so a Force OFF says <paramref name="forcingOff"/>.</summary>
    private void ApplyDebugCameraState(int state, bool forcingOff = false)
    {
        if (state == Constants.DebugCameraToggleQueuedResult)
        {
            // [DEBUGCAM-QUEUED-OFF-NOESCALATE] A queued OFF is no OFF on its way: the DLL queues it only after reading
            // the camera ON, the toggle has not run, and on stock UE 4.18-5.7 it leaves the camera on.
            if (forcingOff) { SetDebugCameraState(true); return; }
            // [W3-DEBUGCAM-QUEUED] A queued ON is neither ON nor OFF yet -- and not "unknown": it will run.
            (DebugCameraState, DebugCameraBadgeColor) = ("Queued", "#D7BA7D");   // amber — pending
            return;
        }
        if (state == Constants.DebugCameraToggleBlockedResult)
        {
            // [DBGCAM-OFF-OVER-QUEUED-ON] Nothing was sent; the earlier toggle of the other direction is still queued. An
            // OFF over a queued ON shows what the ON showed; an ON over a queued OFF shows the camera that is still on.
            if (forcingOff) (DebugCameraState, DebugCameraBadgeColor) = ("Queued", "#D7BA7D");
            else SetDebugCameraState(true);
            return;
        }
        // [DEBUGCAM-FORCEON-CDO] A refused ON read the camera OFF first ("already ON" answers before it).
        SetDebugCameraState(state switch
        {
            1 => true,
            0 or Constants.DebugCameraNoLiveCheatManagerResult => false,
            _ => (bool?)null,
        });
    }

    /// <summary>↻ — re-read and display the live Debug Camera state. The
    /// two-hop reflection read lives DLL-side (get_debug_camera_state); this
    /// is a thin bridge so the UI and CE Lua share one implementation.</summary>
    [RelayCommand]
    private async Task RefreshDebugCameraStateAsync()
    {
        if (_debugCamEntry == null) return;
        try
        {
            ClearError();
            IsDebugCameraBusy = true;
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
            StatusText = $"Debug Camera state read failed: {ex.Message}";
            _log.Error("Console.RefreshDebugCameraState failed", ex);
        }
        finally
        {
            IsDebugCameraBusy = false;
        }
    }

    [RelayCommand]
    private Task ForceDebugCameraOnAsync()  => ForceDebugCameraAsync(wantOn: true);

    [RelayCommand]
    private Task ForceDebugCameraOffAsync() => ForceDebugCameraAsync(wantOn: false);

    /// <summary>"Copy CE Script" — hand off to MainWindow to generate the
    /// Debug Camera [ENABLE]/[DISABLE] memory record and deliver it to
    /// AOBMaker / clipboard.</summary>
    [RelayCommand]
    private void CopyDebugCameraScript() => RequestDebugCameraCeScript?.Invoke();

    /// <summary>
    /// Deterministic enable/disable — delegates to the DLL (set_debug_camera),
    /// which reads state, toggles only when needed, and on a disable the game's
    /// stripped ToggleDebugCamera can't honour, switches the local player's
    /// controller back to the original PlayerController. Idempotent; returns
    /// the resulting state. UI and CE Lua share this one DLL implementation.
    /// </summary>
    private async Task ForceDebugCameraAsync(bool wantOn)
    {
        if (_debugCamEntry == null) return;
        var want = wantOn ? "ON" : "OFF";
        // [CONSOLE-ROWRUN-SELECTED] Not while a Console run is in flight: it may be a ToggleDebugCamera queued on a busy
        // game thread, and this would queue a second toggle that undoes it.
        if (IsRunning)
        {
            StatusText = ConsoleRunText.ForceStillRunningText(want);
            return;
        }
        try
        {
            ClearError();
            IsDebugCameraBusy = true;
            _forcingDebugCamera = true;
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
            _log.Error($"Console.ForceDebugCamera({want}) failed", ex);
        }
        finally
        {
            IsDebugCameraBusy = false;
            _forcingDebugCamera = false;
        }
    }
}
