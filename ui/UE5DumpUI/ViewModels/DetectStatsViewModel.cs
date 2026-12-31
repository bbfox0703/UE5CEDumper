using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.Globalization;
using System.Linq;
using System.Threading.Tasks;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using UE5DumpUI.Core;
using UE5DumpUI.Helpers;
using UE5DumpUI.Models;
using UE5DumpUI.Services;

namespace UE5DumpUI.ViewModels;

/// <summary>
/// Experimental "Detect Player Stats" panel: live confirmation on top of the scorer.
///
/// One button that runs the structural scorer, takes the
/// top-scoring candidate stat fields, and CONFIRMS each against the live game:
///   - a live object of the owning class or a subclass exists (never a template), and
///   - the field holds a plausible numeric value right now (or is a GAS attribute),
///   - plus the static signals the scorer already computes (Max sibling / GAS / flags),
///   - and — opt-in — the field DECREASED across the two most-recent snapshots
///     (capture one, take damage / spend gold, capture again).
///
/// The combined confidence ranks the list; the confident ones are marked
/// "✓ confirmed". This is a LOW-ACCURACY shortlist to verify, never a guarantee —
/// the panel shows a prominent disclaimer. Single-player only. Gated behind the
/// experimental opt-in (the tab is hidden unless ExperimentalEnabled).
/// </summary>
public partial class DetectStatsViewModel : ViewModelBase
{
    private readonly IDumpService _dump;
    private readonly ILoggingService _log;
    private readonly ISnapshotStore? _snapshotStore;

    // Bounds so one "Detect" click can't fan out into thousands of pipe
    // round-trips: score a wide net, but only probe live instances for the
    // top classes.
    private const int MaxCandidates    = 80;   // scored fields kept before probing
    private const int MaxClassesProbed = 30;   // distinct classes we resolve+walk

    // Confirmation boosts folded onto the scorer's FinalScore.
    private const int LiveInstanceBonus      = 2;
    private const int ValuePlausibleBonus    = 3;
    private const int SnapshotDecreasedBonus = 3;
    /// <summary>Confidence at/above which a live+plausible candidate is "confirmed".</summary>
    private const int ConfirmThreshold = 9;

    private static readonly HashSet<string> NumericTypes = new(StringComparer.Ordinal)
    {
        "FloatProperty", "DoubleProperty",
        "IntProperty", "Int64Property", "Int16Property", "Int8Property",
        "UInt32Property", "UInt64Property", "UInt16Property", "ByteProperty",
    };

    /// <summary>Full detected set; <see cref="Results"/> is this filtered by
    /// <see cref="FilterText"/>.</summary>
    private List<DetectedStat> _allResults = new();

    [ObservableProperty] private ObservableCollection<DetectedStat> _results = new();
    /// <summary>Keeps the Results grid's selection and scroll position across filter edits
    /// [KEYWORD-BOX-VIEW-KEEP]; the panel attaches the grid to it.</summary>
    public FilterViewKeeper ResultsView { get; } = new();
    [ObservableProperty] private DetectedStat? _selectedResult;
    /// <summary>Client-side filter on property / class / category name (substring).</summary>
    [ObservableProperty] private string _filterText = "";
    [ObservableProperty] private bool _isBusy;
    /// <summary>The status before any Detect, and again once a run is discarded.</summary>
    private const string IdlePrompt = "Click Detect to shortlist likely HP / MP / Gold fields and confirm them live.";
    [ObservableProperty] private string _statusText = IdlePrompt;
    /// <summary>Opt-in behavioral signal: cross-reference the two most-recent
    /// snapshots and boost fields that decreased (capture → take damage → capture).</summary>
    [ObservableProperty] private bool _useSnapshotSignal;

    /// <summary>Per-session remembered filter keywords (LRU) surfaced as the
    /// filter box's AutoCompleteBox suggestions — see <see cref="KeywordSearchMemory"/>.</summary>
    private readonly KeywordSearchMemory _filterMemory;
    public ObservableCollection<string> FilterHistory => _filterMemory.History;

    // Cross-tab handoffs (same event pattern the other finder panels use).
    public event Action<string>? LocateInGWorld;          // payload = class name
    public event Action<string>? NavigateToInstanceFinder; // payload = class name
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

    public DetectStatsViewModel(IDumpService dump, ILoggingService log,
                                ISnapshotStore? snapshotStore = null, IExperimentalGate? experimentalGate = null)
    {
        _dump = dump;
        _log = log;
        _snapshotStore = snapshotStore;
        _filterMemory = new KeywordSearchMemory(() => (FilterText, Results.Count > 0));
        if (experimentalGate != null)
            experimentalGate.Changed += (_, _) => { if (!experimentalGate.IsEnabled) DiscardRunForExperimentalOff(); };
    }

    /// <summary>[EXPOFF-TEARDOWN] The experimental features went off. This tab is hidden then, and it is not one of the
    /// tabs that lock the opt-in, so the box can be unticked while a Detect runs: the run would go on asking the DLL
    /// for up to <see cref="MaxClassesProbed"/> classes and publish to a hidden tab. It is discarded the way a
    /// disconnect discards it. Rows a finished run published stay for the features to come back: they hold nothing in
    /// the game.</summary>
    private void DiscardRunForExperimentalOff()
    {
        if (!IsBusy) return;
        _detectGen++;
        StatusText = IdlePrompt;
    }

    // [A1-DETECT-REPUBLISH] Bumped by ClearOnDisconnect, and by an untick ([EXPOFF-TEARDOWN]). DetectAsync has no
    // cancellation and its per-class catch swallows every pipe failure, so a run suspended at the disconnect finished
    // anyway and republished the old game's rows. It now compares after every await and bails without touching the rows
    // or the status (InstanceFinder's _searchGen).
    private int _detectGen;

    /// <summary>Drop detected-stat rows so a reconnect never shows fields (and live
    /// addresses) from the previous game. Client-side only — the offline
    /// snapshot corpus is owned by the store, not here.</summary>
    public void ClearOnDisconnect()
    {
        _detectGen++;   // [A1-DETECT-REPUBLISH] a run in flight now publishes nothing
        _allResults = new List<DetectedStat>();
        SelectedResult = null;
        Results.Clear();
        StatusText = IdlePrompt;
    }

    /// <summary>Test seam: the rows a Detect run would publish, without the pipe round trips
    /// behind them.</summary>
    internal void SeedForTests(IEnumerable<DetectedStat> rows)
    {
        _allResults = rows.ToList();
        ApplyFilter();
    }

    [RelayCommand]
    private async Task DetectAsync()
    {
        var gen = _detectGen;   // [A1-DETECT-REPUBLISH] a disconnect after this point moves it
        try
        {
            IsBusy = true;
            SelectedResult = null;   // detach before clearing the selection-bound list
            _allResults = new List<DetectedStat>();   // or a filter typed meanwhile brings the earlier run's rows back
            Results.Clear();
            StatusText = "Scanning candidate stat fields…";

            // 1. Run the shipped scorer (identical machinery to Interesting Properties).
            var batch = await _dump.SearchPropertiesBatchAsync(
                PropertyScoringTable.SeedQueries, types: null, gameOnly: true, limitPerQuery: 200);
            if (gen != _detectGen) return;   // [A1-DETECT-REPUBLISH] disconnected while it ran: publish nothing

            var dedup = new Dictionary<(string, string, int),
                                       (PropertySearchMatch m, PropertyScoringTable.ScoreResult s)>();
            foreach (var env in batch.PerQuery)
            {
                if (env?.Results == null) continue;
                foreach (var m in env.Results)
                {
                    var key = (
                        string.IsNullOrEmpty(m.DefiningClassName) ? m.ClassName : m.DefiningClassName,
                        m.PropName, m.PropOffset);
                    if (dedup.ContainsKey(key)) continue;
                    dedup[key] = (m, PropertyScoringTable.Score(m));
                }
            }
            var pairBonuses = PropertyScoringTable.ComputeStatPairBonuses(dedup.Values.Select(v => v.m));

            var scored = dedup
                .Select(kv =>
                {
                    int pb = pairBonuses.TryGetValue(kv.Key, out var b) ? b : 0;
                    return (kv.Value.m, kv.Value.s, score: kv.Value.s.FinalScore + pb, pair: pb);
                })
                .Where(x => x.score >= PropertyScoringTable.InterestingThreshold)
                .OrderByDescending(x => x.score)
                .Take(MaxCandidates)
                .ToList();

            if (scored.Count == 0)
            {
                StatusText = "No candidate stat fields scored above threshold.";
                return;
            }

            // 2. Optional behavioral signal from the two most-recent snapshots
            //    (runs off the UI thread — see TryLoadDecreasedFieldsAsync).
            var (snapChanges, snapNote) = UseSnapshotSignal
                ? await TryLoadDecreasedFieldsAsync()
                : (new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase), "");
            if (gen != _detectGen) return;   // [A1-DETECT-REPUBLISH] the multi-hundred-ms snapshot await

            // 3. Group by defining class; resolve ONE live instance + ONE walk per
            //    class (bounded), then confirm every candidate field of that class.
            var byClass = scored
                .GroupBy(x => string.IsNullOrEmpty(x.m.DefiningClassName) ? x.m.ClassName : x.m.DefiningClassName)
                .OrderByDescending(g => g.Max(x => x.score))
                .ToList();
            int probeTarget = Math.Min(MaxClassesProbed, byClass.Count);

            var results = new List<DetectedStat>();
            int classesProbed = 0;
            foreach (var grp in byClass)
            {
                if (gen != _detectGen) return;   // [A1-DETECT-REPUBLISH] not even the "Confirming" status
                bool probe = classesProbed < MaxClassesProbed;
                if (probe) classesProbed++;

                StatusText = $"Confirming {grp.Key} ({classesProbed}/{probeTarget})…";

                InstanceWalkResult? walk = null;
                bool liveExists = false;
                if (probe)
                {
                    try
                    {
                        // [MAINWINDOW-NAVIGATE-EXACT-NAME] A live object of the class or a subclass, never a template:
                        // an exact-name lookup confirmed nothing for a class whose live objects are all of a subclass,
                        // and could read a class default object's default subobject, which is not named Default__.
                        var live = await _dump.FindLiveInstanceAsync(grp.Key);
                        if (gen != _detectGen) return;   // [A1-DETECT-REPUBLISH]
                        if (live.Found)
                        {
                            liveExists = true;
                            walk = await _dump.WalkInstanceAsync(live.Address);
                            if (gen != _detectGen) return;   // [A1-DETECT-REPUBLISH]
                        }
                    }
                    catch (Exception ex)
                    {
                        _log.Error($"DetectStats live probe failed for {grp.Key}", ex);
                    }
                }

                foreach (var x in grp)
                {
                    var lf = walk?.Fields?.FirstOrDefault(f =>
                        f.Name == x.m.PropName && f.Offset == x.m.PropOffset);
                    lf = lf?.FixedElements?.FirstOrDefault() ?? lf;   // a fixed array's row holds no value of its own
                    bool plausible = lf != null && IsPlausibleNumeric(lf, out _);
                    bool gas = x.s.IsGasAttribute;
                    bool valueOk = plausible || (gas && liveExists);
                    string liveVal = plausible ? (lf?.TypedValue ?? "") : (gas && liveExists ? "(GAS)" : "");
                    bool decreased = snapChanges.TryGetValue(x.m.PropName, out var snapChg);
                    bool hasMax = x.pair > 0;

                    int conf = x.score
                             + (liveExists ? LiveInstanceBonus : 0)
                             + (plausible ? ValuePlausibleBonus : 0)
                             + (decreased ? SnapshotDecreasedBonus : 0);
                    bool confirmed = liveExists && valueOk && conf >= ConfirmThreshold;

                    results.Add(new DetectedStat
                    {
                        Match = x.m,
                        Category = x.s.Category,
                        BaseScore = x.score,
                        Confidence = conf,
                        IsConfirmed = confirmed,
                        // Carried so an UNCHECKED row cannot render as a checked-and-rejected
                        // one — past the cap every signal is false for a different reason.
                        WasProbed = probe,
                        LiveInstanceExists = liveExists,
                        ValuePlausible = plausible,
                        HasMaxSibling = hasMax,
                        IsGasAttribute = gas,
                        SnapshotDecreased = decreased,
                        LiveValue = liveVal,
                        SnapshotChange = decreased ? (snapChg ?? "") : "",
                    });
                }
            }

            _allResults = results
                .OrderByDescending(r => r.IsConfirmed)
                .ThenByDescending(r => r.Confidence)
                .ThenBy(r => r.ClassName, StringComparer.Ordinal)
                .ToList();
            ApplyFilter();

            int confirmedCount = results.Count(r => r.IsConfirmed);
            // Same cap caveat as Interesting Properties: this panel drives the SAME batch call at
            // the same 200-row-per-query limit, so a common seed ("Max", "Count", "Health") caps
            // routinely and the candidate list is a page, not the pool.
            int cappedQueries = batch.TruncatedQueries.Count;
            var capSuffix = batch.Aborted
                ? "  ⚠ scan cancelled — partial"
                : cappedQueries > 0
                    ? $"  ⚠ {cappedQueries} keyword(s) hit the 200-row cap — more candidates exist"
                    : "";
            // The class-probe cap is its OWN truncation: the row cap above talks
            // about candidates, this one about how many of their classes were live-checked at
            // all. Without it "0 confirmed" reads as "nothing is a stat" when it can mean
            // "we stopped looking after 30 classes".
            int unprobedClasses = byClass.Count - classesProbed;
            var probeSuffix = unprobedClasses > 0
                ? $"  ⚠ {classesProbed} of {byClass.Count} classes live-probed — {unprobedClasses} " +
                  "shown as \"? not checked\""
                : "";
            StatusText =
                $"{results.Count} candidates · {confirmedCount} confirmed"
                + (UseSnapshotSignal ? $" · snapshot: {snapNote}" : "")
                + probeSuffix
                + capSuffix
                + "  — reference only, verify before use.";
        }
        catch (Exception ex)
        {
            // [A1-DETECT-REPUBLISH] A failure of a run the disconnect already superseded must not print over the reset.
            if (gen == _detectGen) StatusText = "Detect failed — see logs.";
            _log.Error("DetectStats detect failed", ex);
        }
        finally
        {
            IsBusy = false;
        }
    }

    /// <summary>
    /// Load the set of field NAMES that DECREASED between the two most-recent
    /// usable snapshots (Mode-B "value went down on damage/spend" signal).
    /// Coarse (matched by property name only, per the panel's low-accuracy
    /// disclaimer) and fully defensive — any failure returns an empty set + note.
    /// </summary>
    private async Task<(Dictionary<string, string> changes, string note)> TryLoadDecreasedFieldsAsync()
    {
        var changes = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        if (_snapshotStore == null) return (changes, "unavailable");
        try
        {
            // SnapshotStore's SQLite runs SYNCHRONOUSLY on the caller (its own docs
            // say "wrap in Task.Run, never the UI thread"). A whole-corpus diff can be
            // multi-hundred-ms, which froze the window ("not responding"), so push it
            // to a thread-pool thread and only touch the result back here.
            var diff = await Task.Run(async () =>
            {
                var snaps = await _snapshotStore.ListSnapshotsAsync();
                var usable = snaps.Where(s => s.IsUsable).Take(2).ToList(); // newest first
                if (usable.Count < 2) return null;
                var filter = new SnapshotDiffFilter
                {
                    Direction = SnapshotDiffDirection.Down,
                    IncludeAddedRemoved = false,
                    MaxRows = 20_000,
                };
                return await _snapshotStore.DiffSnapshotsAsync(usable[1].Id, usable[0].Id, filter);
            });

            if (diff == null) return (changes, "need ≥2 usable snapshots");
            foreach (var row in diff.Changed)
            {
                // First (any) decreased row per field name backs the Δ display. The property search names a fixed array
                // once, so a drop in any of its values is the property's.
                var name = row.IsArrayElement ? row.PropName : FixedArrays.PropertyName(row.PropName);
                if (!changes.ContainsKey(name))
                    changes[name] = $"{row.OldValue} → {row.NewValue}";
            }
            return (changes, $"{diff.Changed.Count} fields decreased");
        }
        catch (Exception ex)
        {
            _log.Error("DetectStats snapshot signal failed", ex);
            return (changes, "error");
        }
    }

    /// <summary>True when the field is a numeric UPROPERTY whose live typed value
    /// parses to a finite number in a sane magnitude (rejects NaN and pointer-sized
    /// mis-reads). Non-zero is NOT required — 0 HP is a valid value.</summary>
    private static bool IsPlausibleNumeric(LiveFieldValue lf, out double val)
    {
        val = 0;
        if (!NumericTypes.Contains(lf.TypeName)) return false;
        var s = (lf.TypedValue ?? "").Trim();
        if (s.Length == 0) return false;
        // TypedValue may carry a trailing annotation (e.g. "100 (0x64)") — try the
        // whole string first, then the leading token.
        if (!double.TryParse(s, NumberStyles.Any, CultureInfo.InvariantCulture, out val))
        {
            var head = s.Split(' ')[0];
            if (!double.TryParse(head, NumberStyles.Any, CultureInfo.InvariantCulture, out val))
                return false;
        }
        return double.IsFinite(val) && Math.Abs(val) < 1e9;
    }

    partial void OnFilterTextChanged(string value)
    {
        ApplyFilter();
        _filterMemory.Schedule(value);
    }

    /// <summary>Rebuild <see cref="Results"/> from <see cref="_allResults"/>,
    /// keeping the pre-sorted order, applying the whitespace-separated AND-terms
    /// filter over the property / class / category names.</summary>
    private void ApplyFilter()
    {
        var terms = ObjectTreeFilter.SplitTerms(FilterText);
        var rows = new List<DetectedStat>();
        foreach (var r in _allResults)
        {
            if (terms.Length > 0
                && !ObjectTreeFilter.MatchesAllTerms(terms, r.PropName, r.ClassName, r.CategoryLabel))
            {
                continue;
            }
            rows.Add(r);
        }
        // Detach before rebuilding the selection-bound list; unchanged rows are not rebuilt.
        ResultsView.Update(Results, rows, () => SelectedResult = null, FilterText);
    }

    // ------------------------------------------------------------------
    // Per-row cross-tab handoffs (mirror InterestingProperties)
    // ------------------------------------------------------------------

    [RelayCommand]
    private void LocateRowInGWorld(DetectedStat? row)
    {
        if (row == null || string.IsNullOrEmpty(row.ClassName)) return;
        LocateInGWorld?.Invoke(row.ClassName);
    }

    [RelayCommand]
    private void OpenInInstanceFinder(DetectedStat? row)
    {
        if (row == null || string.IsNullOrEmpty(row.ClassName)) return;
        NavigateToInstanceFinder?.Invoke(row.ClassName);
    }

    [RelayCommand]
    private async Task CopyPropertyNameAsync(DetectedStat? row)
    {
        if (row == null || string.IsNullOrEmpty(row.PropName)) return;
        var handler = RequestCopyText;
        bool copied = handler is not null && await handler(row.PropName);
        StatusText = copied
            ? $"Copied property name: {row.PropName}"
            : $"Could not copy '{row.PropName}' -- the clipboard refused the write.";
    }
}
