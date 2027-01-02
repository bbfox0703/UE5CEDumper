using System;
using System.Collections.Generic;
using UE5DumpUI.Core;
using UE5DumpUI.Helpers;
using UE5DumpUI.Models;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// One theme: a truncation or deadline signal that exists must reach the user, not be
/// discarded before they see it.
///
/// <para>
/// These cover the pure half: the shared disclosure vocabulary
/// (<see cref="PartialResultNotice"/>) and the xref cell formatter
/// (<see cref="XrefFormat"/>). The VM wiring that feeds them is covered in the
/// per-panel test files.
/// </para>
/// </summary>
public class PartialResultNoticeTests
{
    /// <summary>
    /// When the native disassembler stops early the Props dialog must say it "hit its
    /// instruction budget". Pinned because a truncated list is
    /// indistinguishable from a complete one — the whole point is that a field missing from
    /// it is "not seen", not "not used", and the sentence has to carry that.
    /// </summary>
    [Fact]
    public void DisassemblyBudget_SaysWhatWasTruncatedAndWhatTheAbsenceMeans()
    {
        var s = PartialResultNotice.DisassemblyBudget();
        Assert.Contains("hit its instruction budget", s, StringComparison.Ordinal);
        Assert.Contains("PREFIX", s, StringComparison.Ordinal);
        Assert.Contains("not seen", s, StringComparison.Ordinal);
        Assert.DoesNotContain("yet", s, StringComparison.Ordinal);   // the budget is a count: a second run ends where the first did
        Assert.Contains("stops at the same place", s, StringComparison.Ordinal);
        // and it must not be silently empty — the failure mode of every optional note
        Assert.True(s.Trim().Length > 40, "the note collapsed to nothing: " + s);
    }

    // ---- [W3-XREF-CAP] a result cut off at the cap is a lower bound, with its own cause ----

    [Fact]
    public void BatchCapClause_NamesTheCapAsTheCause_AndCallsTheCountsLowerBounds()
    {
        var s = PartialResultNotice.BatchCapClause(2, 5, 200);
        Assert.Contains("200-result cap", s, StringComparison.Ordinal);
        Assert.Contains("lower bound", s, StringComparison.Ordinal);
        Assert.DoesNotContain("deadline", s, StringComparison.Ordinal);
        Assert.Equal("", PartialResultNotice.BatchCapClause(0, 5, 200));   // nothing capped, nothing said
    }

    [Fact]
    public void BatchCapClause_ClaimsOnlyWhatTheDllKnows()
    {
        // capHit fires when ONE worker reached the cap -- even a worker whose 200th match
        // was its range's last object, with exactly 200 in total. The DLL knows "more MAY exist", never
        // "matched more than" -- the dialog's own "[CAP HIT ... more may exist]" wording.
        var s = PartialResultNotice.BatchCapClause(1, 1, 200);
        Assert.DoesNotContain("more than", s, StringComparison.Ordinal);
        Assert.Contains("reached the 200-result cap", s, StringComparison.Ordinal);
        Assert.Contains("more may exist", s, StringComparison.Ordinal);
    }

    [Fact]
    public void FunctionsSummary_CappedCell_ShowsALowerBound_AndIsNotAPartialCell()
    {
        var xrefs = new List<PropertyXrefMatch>
        {
            new() { FunctionName = "A" }, new() { FunctionName = "B" }, new() { FunctionName = "C" },
        };
        var cell = XrefFormat.FunctionsSummary(xrefs, deadlineHit: false, capHit: true);
        Assert.StartsWith("3+ ·", cell, StringComparison.Ordinal);
        Assert.False(XrefFormat.IsPartialCell(cell));   // a re-run asks for the same cap: it cannot find more
    }

    [Fact]
    public void XrefDialogStatus_Capped_SaysOnlyTheFirstNAreListed()
    {
        var res = new FindPropertyXrefsResult
        {
            Xrefs = new List<PropertyXrefMatch> { new() { FunctionName = "A" } },
            Scan = new PropertyXrefScanStats
            {
                FunctionsScanned = 10, FunctionsWithScript = 900, ObjectsTotal = 100, CapHit = true, Cap = 1,
            },
        };
        var s = XrefFormat.XrefDialogStatus(res, classMode: true);
        Assert.Contains("1+ function(s)", s, StringComparison.Ordinal);
        Assert.Contains("CAP HIT", s, StringComparison.Ordinal);
        Assert.Contains("900+ matched", s, StringComparison.Ordinal);   // summed over workers that each self-capped
    }

    [Fact]
    public void XrefDialogStatus_DeadlineOnly_HasNoCapWording()
    {
        // The control: the deadline keeps its own words, and a scan that was not
        // capped says nothing about a cap.
        var res = new FindPropertyXrefsResult
        {
            Xrefs = new List<PropertyXrefMatch>(),
            Scan = new PropertyXrefScanStats { FunctionsScanned = 10, ObjectsTotal = 100, DeadlineHit = true },
        };
        var s = XrefFormat.XrefDialogStatus(res, classMode: false);
        Assert.Contains("DEADLINE HIT", s, StringComparison.Ordinal);
        Assert.DoesNotContain("CAP", s, StringComparison.Ordinal);
    }

    // ---- [W4-RELATED-STOPS] each cause the related-object walk stopped for, in its own words ----

    [Fact]
    public void RelatedStopsClause_NamesEachCauseSeparately()
    {
        var all = PartialResultNotice.RelatedStopsClause(new RelatedObjectsStops
        {
            ResultCapHit = true, OwnedCapHit = true, VisitCapHit = true, DeadlineHit = true, Cancelled = true,
            MaxResults = 128, MaxOwned = 64, MaxVisited = 200000, DeadlineMs = 8000,
        });
        Assert.Contains("128-row limit", all, StringComparison.Ordinal);
        Assert.Contains("64 owned sub-objects", all, StringComparison.Ordinal);
        Assert.Matches(@"following 200\D?000 pointers", all);   // the group separator is the culture's
        Assert.Contains("8 s time budget", all, StringComparison.Ordinal);
        Assert.Contains("cancelled", all, StringComparison.Ordinal);
    }

    [Fact]
    public void RelatedStopsClause_OneCauseSaysOnlyThatCause()
    {
        var capOnly = PartialResultNotice.RelatedStopsClause(
            new RelatedObjectsStops { ResultCapHit = true, MaxResults = 128, DeadlineMs = 8000 });
        Assert.Contains("128-row limit", capOnly, StringComparison.Ordinal);
        Assert.DoesNotContain("time budget", capOnly, StringComparison.Ordinal);
        Assert.DoesNotContain("cancelled", capOnly, StringComparison.Ordinal);
    }

    [Fact]
    public void RelatedStopsClause_AFinishedWalk_OrAnOlderDll_SaysNothing()
    {
        // The control, green before and after.
        Assert.Equal("", PartialResultNotice.RelatedStopsClause(null));
        Assert.Equal("", PartialResultNotice.RelatedStopsClause(new RelatedObjectsStops { MaxResults = 128 }));
    }

    // ==================================================================
    // The advice must name a lever the panel actually has.
    // ==================================================================

    /// <summary>
    /// RowCap takes the advice as a parameter precisely so each caller supplies its OWN
    /// levers: advice lifted from another panel ("…or raise Max" from Instance Finder, which
    /// owns an InstanceSearchCap NumericUpDown) points, on a panel without that control, at
    /// something the user can hunt for and never find.
    /// </summary>
    [Fact]
    public void RowCap_puts_the_callers_advice_in_the_sentence()
    {
        var s = PartialResultNotice.RowCap(200, "matches", "narrow it with a Type filter");

        Assert.Contains("STOPPED at the 200-row cap", s);
        Assert.Contains("more matches exist", s);
        Assert.Contains("narrow it with a Type filter", s);
    }

    [Fact]
    public void RowCap_thousands_separates_the_cap_so_100000_is_readable()
        => Assert.Contains("100,000-row cap",
                           PartialResultNotice.RowCap(100000, "functions", "x"));

    /// <summary>
    /// One vocabulary, not four. Every disclosure here carries the ⚠ marker and an em
    /// dash before the consequence — the phrasing of [CLASSTOTAL] / [CONTAINERCAP].
    /// </summary>
    [Theory]
    [InlineData("cancel")]
    [InlineData("rowcap")]
    [InlineData("scan-deadline")]
    [InlineData("batch")]
    public void Every_notice_uses_the_shared_marker_and_em_dash(string which)
    {
        var s = which switch
        {
            "cancel"        => PartialResultNotice.Cancelled(),
            "rowcap"        => PartialResultNotice.RowCap(10, "matches", "narrow it"),
            "scan-deadline" => PartialResultNotice.ScanSuffix(5, 10, 1, deadlineHit: true,
                                   deepScan: false, deepElemCap: 256, anyContainerMatch: false),
            _               => PartialResultNotice.BatchPartialClause(2, 9),
        };

        Assert.Contains("⚠", s);
        Assert.Contains("—", s);
    }

    // ==================================================================
    // The [scanned X/Y] suffix must discriminate.
    // ==================================================================

    [Fact]
    public void ScanSuffix_is_empty_when_no_scan_ran()
        => Assert.Equal("", PartialResultNotice.ScanSuffix(0, 0, 0, false, false, 256, false));

    [Fact]
    public void ScanSuffix_complete_shallow_scan_carries_no_warning()
    {
        var s = PartialResultNotice.ScanSuffix(430112, 430112, 812,
                    deadlineHit: false, deepScan: false, deepElemCap: 256,
                    anyContainerMatch: true);

        Assert.Equal("  [scanned 430,112/430,112 in 812ms]", s);
        Assert.DoesNotContain("⚠", s);
    }

    [Fact]
    public void ScanSuffix_deadline_says_the_scan_is_partial_and_retryable()
    {
        var s = PartialResultNotice.ScanSuffix(120000, 430112, 15004,
                    deadlineHit: true, deepScan: false, deepElemCap: 256,
                    anyContainerMatch: false);

        Assert.Contains("DEADLINE HIT", s);
        Assert.Contains("partial", s);
        Assert.Contains("retry", s);
    }

    /// <summary>
    /// The heart of it. A deep MISS has a SECOND bound the suffix must mention: the deep
    /// descent probes at most N elements per container, so "scanned 430,112/430,112" with
    /// no warning reads as an exhaustive negative when the cap could have ended it.
    /// </summary>
    [Fact]
    public void ScanSuffix_deep_miss_discloses_the_element_cap_so_a_miss_is_not_read_as_absence()
    {
        var s = PartialResultNotice.ScanSuffix(430112, 430112, 4210,
                    deadlineHit: false, deepScan: true, deepElemCap: 256,
                    anyContainerMatch: false);

        Assert.Contains("deep descent", s);
        Assert.Contains("256 element(s) per container", s);
        Assert.Contains("not proof of absence", s);
    }

    /// <summary>
    /// On a deep HIT the cap did not stand between the user and the answer, so the
    /// caveat would be noise — but the suffix must still say the deep pass ran, because
    /// the numbers it quotes are the DEEP pass's (the shallow pass's counters would describe
    /// a pass that had nothing to do with the answer).
    /// </summary>
    [Fact]
    public void ScanSuffix_deep_hit_names_the_pass_but_drops_the_cap_caveat()
    {
        var s = PartialResultNotice.ScanSuffix(430112, 430112, 4210,
                    deadlineHit: false, deepScan: true, deepElemCap: 256,
                    anyContainerMatch: true);

        Assert.Contains("deep descent", s);
        Assert.DoesNotContain("not proof of absence", s);
        Assert.DoesNotContain("⚠", s);
    }

    /// <summary>Both bounds can bite at once; neither may swallow the other.</summary>
    [Fact]
    public void ScanSuffix_deep_miss_after_a_deadline_reports_BOTH_bounds()
    {
        var s = PartialResultNotice.ScanSuffix(9000, 430112, 15004,
                    deadlineHit: true, deepScan: true, deepElemCap: 64,
                    anyContainerMatch: false);

        Assert.Contains("DEADLINE HIT", s);
        Assert.Contains("64 element(s) per container", s);
    }

    /// <summary>The cap the user actually set is the one named, not a constant.</summary>
    [Fact]
    public void ScanSuffix_names_the_users_own_element_cap()
        => Assert.Contains("1,024 element(s)",
               PartialResultNotice.ScanSuffix(1, 2, 3, false, true, 1024, false));

    // ==================================================================
    // A timed-out xref sweep must not be written as a bare 0.
    // ==================================================================

    /// <summary>
    /// The exact hazard: a row whose game-wide bytecode sweep hit the DLL's 30 s budget,
    /// written as "0", reads to the user as "no Blueprint function touches this field, so
    /// freezing it is safe".
    /// </summary>
    [Fact]
    public void FunctionsSummary_zero_after_a_deadline_is_not_the_same_cell_as_a_clean_zero()
    {
        var clean   = XrefFormat.FunctionsSummary(new List<PropertyXrefMatch>(), deadlineHit: false);
        var partial = XrefFormat.FunctionsSummary(new List<PropertyXrefMatch>(), deadlineHit: true);

        Assert.Equal("0", clean);
        Assert.NotEqual(clean, partial);
        Assert.Contains("partial", partial);
    }

    [Fact]
    public void FunctionsSummary_marks_a_partial_hit_list_too()
    {
        var xrefs = new List<PropertyXrefMatch>
        {
            new() { FunctionName = "ReceiveTick" },
            new() { FunctionName = "OnDamaged" },
            new() { FunctionName = "OnHealed" },
        };

        Assert.Equal("3 · ReceiveTick, OnDamaged, …", XrefFormat.FunctionsSummary(xrefs));
        Assert.Contains("partial", XrefFormat.FunctionsSummary(xrefs, deadlineHit: true));
    }

    /// <summary>
    /// The batch loops skip rows that already carry a cell. A PARTIAL cell must not be
    /// treated as done — re-running it can still find something, and treating it as
    /// cached would make the partial answer permanent for the session.
    /// </summary>
    [Theory]
    [InlineData(null, false)]
    [InlineData("", false)]
    [InlineData("0", false)]
    [InlineData("2 · A, B", false)]
    [InlineData("—", false)]
    [InlineData("0 ⚠ partial", true)]
    [InlineData("2 · A, B ⚠ partial", true)]
    public void IsPartialCell_only_flags_cells_the_deadline_truncated(string? cell, bool expected)
        => Assert.Equal(expected, XrefFormat.IsPartialCell(cell));

    [Theory]
    [InlineData(null, false)]
    [InlineData("", false)]
    [InlineData("—", false)]
    [InlineData("0 ⚠ partial", false)]
    [InlineData("0", true)]
    [InlineData("200+ · A, B, …", true)]
    public void IsAnswer_keeps_what_a_second_scan_would_not_better(string? cell, bool expected)
        => Assert.Equal(expected, XrefFormat.IsAnswer(cell));

    // ---- [PARTIAL-UNIT-PLURAL] a counted noun is passed whole, singular and plural, never built from "s" ----
    //
    // The clauses wrote "{unit}(s)" and "{unit}s", so Find Func's "class" read "2 of 5 class(s) ... a 0 on those
    // classs". The plural is the caller's; the noun agrees with the total, the verb and "that / those" with the count.

    [Fact]
    public void BatchPartialClause_TakesTheCallersPlural()
    {
        var s = PartialResultNotice.BatchPartialClause(2, 5, "class", units: "classes");
        Assert.Contains("2 of 5 classes hit the scan deadline and are marked partial", s, StringComparison.Ordinal);
        Assert.Contains("a 0 on those classes means", s, StringComparison.Ordinal);
        Assert.DoesNotContain("(s)", s, StringComparison.Ordinal);
        Assert.DoesNotContain("classs", s, StringComparison.Ordinal);
    }

    [Fact]
    public void BatchPartialClause_OneOfOne_IsSingular()
    {
        var s = PartialResultNotice.BatchPartialClause(1, 1);
        Assert.Contains("1 of 1 row hit the scan deadline and is marked partial", s, StringComparison.Ordinal);
        Assert.Contains("a 0 on that row means", s, StringComparison.Ordinal);
    }

    [Fact]
    public void BatchPartialClause_DefaultPlural_IsTheUnitPlusS()
    {
        // CONTROL: the callers that count rows keep their wording, without the "(s)".
        var s = PartialResultNotice.BatchPartialClause(3, 40);
        Assert.Contains("3 of 40 rows hit the scan deadline and are marked partial", s, StringComparison.Ordinal);
        Assert.Contains("a 0 on those rows means", s, StringComparison.Ordinal);
    }

    [Fact]
    public void BatchCapClause_TakesTheCallersPlural_AndAgrees()
    {
        var many = PartialResultNotice.BatchCapClause(2, 5, 200, "class", units: "classes");
        Assert.Contains("2 of 5 classes reached the 200-result cap", many, StringComparison.Ordinal);
        Assert.Contains("their counts (shown as N+) are lower bounds", many, StringComparison.Ordinal);
        var one = PartialResultNotice.BatchCapClause(1, 1, 200, "class", units: "classes");
        Assert.Contains("1 of 1 class reached the 200-result cap", one, StringComparison.Ordinal);
        Assert.Contains("its count (shown as N+) is a lower bound", one, StringComparison.Ordinal);
    }

    [Fact]
    public void BatchNotAnalysedClause_Agrees()
    {
        Assert.Contains("2 of 9 functions were NOT analysed", PartialResultNotice.BatchNotAnalysedClause(2, 9),
            StringComparison.Ordinal);
        var one = PartialResultNotice.BatchNotAnalysedClause(1, 9);
        Assert.Contains("1 of 9 functions was NOT analysed", one, StringComparison.Ordinal);
        Assert.Contains("its \"n/a\" is not a 0", one, StringComparison.Ordinal);
    }

    /// <summary>[UI-TEXT-3863-2027-01-02] The disassembler's budget is a count of instructions: the same function
    /// stops at the same one, so neither "yet" nor "again" may be promised.</summary>
    [Fact]
    public void BatchBudgetClause_SaysThatARerunStopsAtTheSamePlace()
    {
        var many = PartialResultNotice.BatchBudgetClause(2, 9);
        Assert.Contains("2 of 9 functions hit the disassembler's instruction budget and are marked partial", many,
            StringComparison.Ordinal);
        Assert.Contains("stops at the same place", many, StringComparison.Ordinal);
        Assert.DoesNotContain("YET", many, StringComparison.Ordinal);
        var one = PartialResultNotice.BatchBudgetClause(1, 1);
        Assert.Contains("1 of 1 function hit", one, StringComparison.Ordinal);
        Assert.Contains("is marked partial", one, StringComparison.Ordinal);
        Assert.Equal("", PartialResultNotice.BatchBudgetClause(0, 9));
    }

    /// <summary>A reference scan that ran out of time keeps nothing of where it was.</summary>
    [Fact]
    public void DeadlineClause_DoesNotPromiseToContinue()
    {
        Assert.DoesNotContain("continue", PartialResultNotice.DeadlineClause, StringComparison.Ordinal);
        Assert.Contains("starts over", PartialResultNotice.DeadlineClause, StringComparison.Ordinal);
    }

    [Fact]
    public void BatchPartialClause_is_silent_when_nothing_was_partial()
        => Assert.Equal("", PartialResultNotice.BatchPartialClause(0, 40));

    /// <summary>The roll-up must spell out what a 0 on those rows means, because the
    /// cell marker alone is easy to read as a rendering artefact.</summary>
    [Fact]
    public void BatchPartialClause_explains_what_a_zero_on_a_partial_row_means()
    {
        var s = PartialResultNotice.BatchPartialClause(3, 40);

        Assert.Contains("3 of 40", s);
        Assert.Contains("deadline", s);
        Assert.Contains("not found YET", s);
    }
}
