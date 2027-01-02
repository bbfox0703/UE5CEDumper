namespace UE5DumpUI.Core;

/// <summary>
/// The single vocabulary for telling the user "what you are looking at is not the whole
/// answer".
///
/// <para>
/// A truncation signal that is discarded before it reaches the user turns a page into a
/// claim about the whole: a capped picker reads as a complete class census, a capped
/// function list as a positive claim about the GAME, and a batch xref cell showing
/// <c>0</c> for a sweep that timed out as "nothing references this field, so freezing it
/// is safe".
/// </para>
/// <para>
/// The wording therefore lives HERE rather than being re-invented per panel, and it
/// matches the phrasing of
/// <c>[CLASSTOTAL-2026-08-18]</c>'s <c>"⚠ STOPPED at the N-row cap — …"</c> and
/// <c>[CONTAINERCAP-2026-08-18]</c>'s <c>"⚠ showing N of M"</c>
/// (<see cref="ContainerTruncation"/>). Three rules hold across all of them: the marker
/// is <c>⚠</c>, the separator is an em dash, and the sentence always names the CAUSE
/// before the consequence — a bare "partial" tells the reader nothing they can act on.
/// </para>
/// <para>Pure string building, no Avalonia, no I/O — unit-testable without a VM.</para>
/// </summary>
public static class PartialResultNotice
{
    /// <summary>
    /// The scan was stopped before it finished (user cancel, client gone, shutdown).
    /// Leading double space so a caller can append it straight onto a status line.
    /// </summary>
    /// <param name="noun">What is partial, as it reads in "this {noun} is partial".</param>
    public static string Cancelled(string noun = "list")
        => $"  ⚠ SCAN CANCELLED — this {noun} is partial";

    /// <summary>
    /// The collector stopped at a row cap, so the result is a page of a larger pool.
    /// </summary>
    /// <param name="cap">The cap that was actually applied (not the caller's request —
    /// the DLL may clamp).</param>
    /// <param name="thing">Plural noun for what exists beyond the cap ("matches",
    /// "functions", "classes").</param>
    /// <param name="advice">What the user can do about it. MUST be reachable from the
    /// panel showing the message: advice copied from another panel can name a control
    /// ("raise Max") that this panel does not have.</param>
    public static string RowCap(int cap, string thing, string advice)
        => $"  ⚠ STOPPED at the {cap:N0}-row cap — more {thing} exist; {advice}";

    /// <summary>
    /// The ", or raise Max above N" clause — <b>empty at the ceiling</b>, where raising is not
    /// possible and saying so would advise raising a control that cannot go higher.
    ///
    /// <para>⚠ <b>Shared on purpose.</b> A panel with a Max control calls this rather
    /// than writing the rule again; <c>RaiseMaxClauseTests</c> checks the panels it lists.
    /// What it guards against is ADVICE drifting from the CONTROLS a panel actually has,
    /// so its guard belongs
    /// beside the sentence it guards, not beside each control.</para>
    ///
    /// <para>Returns "" — never null — so a caller can concatenate it unconditionally.</para>
    /// </summary>
    /// <param name="currentCap">The Max the operation was sent with, captured before it ran. Not the Max box read after
    /// it: the box can change while the operation runs, and a later read then names a cap the result never had.</param>
    /// <param name="ceiling">The highest that control will accept: its NumericUpDown's Maximum.</param>
    public static string RaiseMaxClause(int currentCap, int ceiling)
        => currentCap < ceiling ? $", or raise Max above {currentCap:N0}" : "";

    /// <summary>
    /// Clause for a time-budgeted scan that ran out of budget. Not prefixed with spaces:
    /// it is embedded inside a bracketed suffix by <see cref="ScanSuffix"/>.
    /// </summary>
    public const string DeadlineClause = "⚠ DEADLINE HIT, this scan is partial; a retry starts over";

    /// <summary>
    /// Marker for a grid CELL, which has no room for a sentence. Appended to the cell's
    /// own value so <c>0</c> (a real, complete "nothing references this") and
    /// <c>0 ⚠ partial</c> (the sweep timed out and found nothing YET) stop looking
    /// identical. The full explanation goes in the panel's status line.
    /// </summary>
    public const string CellMarker = " ⚠ partial";

    /// <summary>[FERN-REVIEW-REST-2026-12-23] Objects that matched a group scan and were let go so the session fits the
    /// game's memory. Not a deadline or a row cap, and nothing a refine can undo. Empty when none were.</summary>
    public static string GroupObjectsDropped(long dropped)
        => dropped > 0 ? "  " + Res.Format("str.ValueSearch.GroupDropped", dropped) : "";

    /// <summary>
    /// Roll-up clause for a batch that produced <paramref name="partialUnits"/> partial
    /// results out of <paramref name="totalUnits"/>. Empty when nothing was partial, so a
    /// caller can append it unconditionally.
    /// </summary>
    /// <param name="unit">What is being counted, singular: the thing the loop scans once per, such as a row or a
    /// class. A loop whose one scan of a class serves many rows counts classes, not rows.</param>
    /// <param name="units">The plural of <paramref name="unit"/>, whole; null = unit + "s", right for "row" and
    /// "function". [PARTIAL-UNIT-PLURAL] Whole, because a plural built from fragments ("{unit}(s)", "{unit}s")
    /// misspells "class", and a whole word per number is also the only shape a translation can take.</param>
    public static string BatchPartialClause(int partialUnits, int totalUnits, string unit = "row",
                                            string? units = null)
    {
        if (partialUnits <= 0) return "";
        var plural = units ?? unit + "s";
        var those = partialUnits == 1 ? "that " + unit : "those " + plural;
        return $" ⚠ {partialUnits:N0} of {totalUnits:N0} {(totalUnits == 1 ? unit : plural)} hit the scan deadline and "
             + $"{(partialUnits == 1 ? "is" : "are")} marked partial — a 0 on {those} means \"not found YET\", not \"none\".";
    }

    /// <summary>
    /// [UI-TEXT-3863-2027-01-02] Roll-up clause for a batch in which <paramref name="partial"/> functions ran past what
    /// the disassembler reads of one. That is a count of instructions, not a time: a re-run stops at the same one, so
    /// <see cref="BatchPartialClause"/>'s "not found YET" would send the user round again. Empty when none did.
    /// </summary>
    public static string BatchBudgetClause(int partial, int total)
        => partial <= 0 ? ""
         : $" ⚠ {partial:N0} of {total:N0} {(total == 1 ? "function" : "functions")} hit the disassembler's instruction "
           + $"budget and {(partial == 1 ? "is" : "are")} marked partial — fields may be missing there, a 0 is not "
           + "\"none\", and running it again stops at the same place.";

    /// <summary>
    /// [W3-XREF-CAP] Roll-up clause for a batch in which <paramref name="cappedUnits"/> units hit the result cap.
    /// Its own cause and its own consequence: a capped unit is never "0", and re-running it cannot find more
    /// (the same cap is asked for again), so <see cref="BatchPartialClause"/>'s wording fits neither. Empty when
    /// nothing was capped.
    /// </summary>
    public static string BatchCapClause(int cappedUnits, int totalUnits, int cap, string unit = "row",
                                        string? units = null)
    {
        if (cappedUnits <= 0) return "";
        var plural = units ?? unit + "s";   // [PARTIAL-UNIT-PLURAL] see BatchPartialClause
        var counts = cappedUnits == 1 ? "its count (shown as N+) is a lower bound"
                                      : "their counts (shown as N+) are lower bounds";
        return $" ⚠ {cappedUnits:N0} of {totalUnits:N0} {(totalUnits == 1 ? unit : plural)} reached the {cap:N0}-result "
             + $"cap — {counts}: only the first {cap:N0} are listed, and more may exist.";
    }

    /// <summary>
    /// [W4-RELATED-STOPS] The Related Objects status clause: each cause the walk stopped for, in its own words.
    /// A refused object means more EXIST; a budget that ran out, or a cancel, means more MAY exist. Empty when
    /// the walk finished, or when an older DLL did not say.
    /// </summary>
    public static string RelatedStopsClause(UE5DumpUI.Models.RelatedObjectsStops? s)
    {
        var parts = RelatedStopCauses(s);
        return parts.Count == 0 ? "" : " ⚠ Not the whole graph: " + string.Join("; ", parts) + ".";
    }

    /// <summary>Each cause a Related Objects walk stopped for, in its own words; none when it finished or an older DLL
    /// did not say.</summary>
    internal static System.Collections.Generic.List<string> RelatedStopCauses(UE5DumpUI.Models.RelatedObjectsStops? s)
    {
        var parts = new System.Collections.Generic.List<string>();
        if (s == null) return parts;
        if (s.ResultCapHit)
            parts.Add($"the list is full at its {s.MaxResults:N0}-row limit and more related objects exist");
        if (s.OwnedCapHit)
            parts.Add($"it stopped after {s.MaxOwned:N0} owned sub-objects and more exist");
        if (s.VisitCapHit)
            parts.Add($"it stopped after following {s.MaxVisited:N0} pointers (a very large container), "
                      + "so owned objects past that point were not examined");
        if (s.DeadlineHit)
            parts.Add($"it ran out of its {s.DeadlineMs / 1000.0:0.#} s time budget, "
                      + "so owned objects past that point were not examined");
        if (s.Cancelled)
            parts.Add("it was cancelled, so the list is incomplete");
        return parts;
    }

    /// <summary>
    /// [W3-BATCH-METHOD] Cell value for a row whose analysis never RAN, so it cannot read as a real
    /// <c>0</c> ("analysed, nothing touched"). The full explanation goes in the status line
    /// (<see cref="BatchNotAnalysedClause"/>).
    /// </summary>
    public const string NotAnalysedCell = "n/a";

    /// <summary>
    /// [W3-BATCH-METHOD] Roll-up clause for a batch in which <paramref name="notAnalysed"/> units were
    /// never analysed. Empty when none were, so a caller can append it unconditionally.
    /// </summary>
    public static string BatchNotAnalysedClause(int notAnalysed, int totalUnits, string unit = "function",
                                                string? units = null)
    {
        if (notAnalysed <= 0) return "";
        var plural = units ?? unit + "s";   // [PARTIAL-UNIT-PLURAL] see BatchPartialClause
        var one = notAnalysed == 1;
        return $" ⚠ {notAnalysed:N0} of {totalUnits:N0} {(totalUnits == 1 ? unit : plural)} {(one ? "was" : "were")} NOT "
             + "analysed (native code this build cannot disassemble, or a Blueprint with no readable bytecode) — "
             + $"{(one ? "its" : "their")} \"{NotAnalysedCell}\" is not a 0.";
    }

    /// <summary>
    /// A group scan kept fewer WITNESSES per slot than the slot actually matched.
    ///
    /// <para>
    /// The odd one out among these notices: nothing about the result set is missing —
    /// every matching object is present and every row is correct. What is capped is the
    /// per-slot list of FIELDS that satisfied the slot, i.e. the "All fields" popup and
    /// the row's <c>(+N)</c> annotation. Saying "results are partial" here would be
    /// false; the sentence has to name the witness list specifically, which is why it
    /// is not <see cref="RowCap"/>.
    /// </para>
    /// <para>
    /// The flag reaches the panel in the DLL's reply, not just in the DLL's own log:
    /// without it the panel cannot say this, and a matched field reads as a missed one.
    /// </para>
    /// </summary>
    /// <param name="cap">The cap the DLL actually applied (after its own clamp), or 0
    /// when an older DLL sent the flag without the number.</param>
    public static string PerSlotWitnessCap(int cap)
        => cap > 0
            ? $"  ⚠ a slot matched more than {cap:N0} fields — only that many were kept, so "
              + "\"All fields\" is a page and a later Changed/Decreased refine can re-read "
              + "only what was kept; use more distinctive values."
            : "  ⚠ a slot matched more fields than the per-slot cap kept — so \"All fields\" "
              + "is a page and a later Changed/Decreased refine can re-read only what was "
              + "kept; use more distinctive values.";

    /// <summary>
    /// The native x64 disassembler (Path 2) stopped at its instruction budget, so the
    /// recovered field list is a PREFIX of what the function touches.
    ///
    /// <para>
    /// Its own sentence because the consequence is the dangerous direction of the
    /// question this dialog is used to answer. "Which functions write this field?" is
    /// asked in order to conclude *nothing does, so freezing it is safe* — and a
    /// budget-truncated scan produces exactly the same empty/short list as a genuine
    /// absence. Denken computes the flag and it crosses the wire for this sentence; a
    /// flag that stops at the DLL's log leaves a truncated list looking exhaustive.
    /// </para>
    /// </summary>
    public static string DisassemblyBudget()
        => "  ⚠ the disassembler hit its instruction budget — this list is a PREFIX of what "
         + "the function touches, so a field missing here is \"not seen\", not \"not used\", "
         + "and running it again stops at the same place.";

    /// <summary>
    /// A refine pass whose INPUT was already truncated. The refine itself completed;
    /// what is partial is the set it was allowed to see.
    ///
    /// <para>
    /// Worth its own sentence because the consequence differs from a plain cap: pruning
    /// a truncated set yields survivors that are correct individually and incomplete
    /// collectively, so the usual "narrow it further" advice makes things worse — the
    /// only repair is to redo the pass that truncated. Without it, a Value Search Next Scan
    /// after a First Scan that announced the truncation would silently drop both that note
    /// and the picker's "Counts are partial" badge, which reads as the problem having gone
    /// away.
    /// </para>
    /// </summary>
    /// <param name="priorPass">The pass that truncated, named as the user's button.</param>
    public static string InheritedTruncation(string priorPass = "First Scan")
        => $"  ⚠ the {priorPass} it refined was TRUNCATED — these survivors are a subset of a "
         + $"partial set, so a match that never entered it cannot appear here; re-run {priorPass} "
         + $"with a longer timeout or a narrower predicate.";

    /// <summary>
    /// A DERIVED list — autocomplete suggestions, facets, a distinct-value dropdown —
    /// computed from a page that stopped at a cap, and therefore not the set of values
    /// that exist.
    ///
    /// <para>
    /// Distinct from <see cref="RowCap"/>, which describes the capped list itself. This
    /// describes something built OUT of it, where the consequence is different and worse:
    /// the panel's own status line may already admit the cap, while a dropdown beside it
    /// silently presents its contents as the complete set of choices, and a value that
    /// exists only past the cap looks like a value that does not exist.
    /// </para>
    /// </summary>
    /// <param name="listName">Plural, as it reads in "{listName} are derived from" —
    /// e.g. "Super / Package suggestions".</param>
    /// <param name="shown">Rows the page actually contained.</param>
    /// <param name="total">Rows in the pool.</param>
    /// <param name="unit">Plural noun for a row ("classes", "functions").</param>
    public static string DerivedListFromCappedPage(string listName, int shown, int total, string unit)
        => $"⚠ {listName} are derived from the {shown:N0} {unit} loaded, not all {total:N0} — "
         + $"a value that only occurs past the cap is not offered here; type it in.";

    /// <summary>
    /// The <c>[scanned X/Y in Zms]</c> suffix for a reverse-address container scan.
    ///
    /// <para>
    /// So the user can tell a clean miss from a truncated scan, it says when the
    /// recursive DEEP pass ran and names both of its bounds — the deadline and a
    /// per-container element probe cap — so a deep miss caused by the cap does not
    /// read as proof of absence.
    /// </para>
    /// </summary>
    /// <param name="scanned">Objects the reported pass walked.</param>
    /// <param name="total">Objects in GObjects.</param>
    /// <param name="durationMs">Wall time of every pass that ran, summed.</param>
    /// <param name="deadlineHit">Either pass ran out of its time budget.</param>
    /// <param name="deepScan">The recursive deep descent ran (shallow found nothing).</param>
    /// <param name="deepElemCap">Per-container element probe cap used by the deep pass.</param>
    /// <param name="anyContainerMatch">Whether any container match came back. The
    /// element-cap caveat is only worth saying on a MISS — on a hit the cap did not
    /// stand between the user and their answer.</param>
    public static string ScanSuffix(int scanned, int total, long durationMs,
                                    bool deadlineHit, bool deepScan, int deepElemCap,
                                    bool anyContainerMatch)
    {
        // total == 0 means the scan never ran (or the DLL predates the stats block);
        // inventing a "0/0" suffix would be a claim we cannot back.
        if (total <= 0) return "";

        var pass = deepScan ? "scanned (incl. deep descent) " : "scanned ";
        var body = $"{pass}{scanned:N0}/{total:N0} in {durationMs:N0}ms";

        var caveats = new List<string>(2);
        if (deadlineHit) caveats.Add(DeadlineClause);
        // The deep descent probes at most N elements per container, so a deep miss is
        // bounded by that cap as well as by the clock. Say so, or the user reads the
        // miss as proof the value is in no container.
        if (deepScan && !anyContainerMatch)
            caveats.Add($"⚠ the deep descent probes at most {deepElemCap:N0} element(s) per container, "
                      + "so this miss is not proof of absence");

        return caveats.Count == 0
            ? $"  [{body}]"
            : $"  [{body} — {string.Join(" — ", caveats)}]";
    }
}
