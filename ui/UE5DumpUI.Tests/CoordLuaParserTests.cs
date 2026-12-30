using System;
using System.Linq;
using UE5DumpUI.Models;
using UE5DumpUI.Services;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// Lua re-import — docs/teleport-coord-library-spec.md §4.4.
/// The parser's whole value is tolerating hand edits, so most of these feed it
/// deliberately mangled input. The four "do NOT inherit from AOBMaker" defects each
/// get their own test.
/// </summary>
public class CoordLuaParserTests
{
    private static string Wrap(string body) =>
        "-- @UE5CD:COORDS v1\nlocal COORDS = {\n" + body + "\n}\n-- @UE5CD:END\n";

    private const string OneEntry =
        "  { uid='k3f9', label='Chest 1', group='Chest', map='Map01', " +
        "x=87668.672, y=-24858.674, z=341.376, pitch=335.01, yaw=26.16, roll=0 },";

    // ── Happy path + round trip ─────────────────────────────────────────

    [Fact]
    public void Parse_OverflowingCoordinate_IsReported_NotImportedAsTheOrigin()
    {
        // [A3-COORD-NONFINITE] The number regex keeps the NaN / Infinity WORDS out, but 1e400 matches it and overflows to
        // +Infinity -- which must not be stored as 0 without an issue.
        var r = CoordLuaParser.Parse(Wrap("  { uid='a', label='A', map='M', x=1e400, y=2, z=3 },"));
        Assert.Empty(r.Entries);
        Assert.Contains(r.Issues, i => i.Column == "x");
    }

    [Fact]
    public void Parse_ReadsAGeneratedEntry()
    {
        var r = CoordLuaParser.Parse(Wrap(OneEntry));
        var e = Assert.Single(r.Entries);
        Assert.Equal("k3f9", e.Uid);
        Assert.Equal("Chest 1", e.Label);
        Assert.Equal("Chest", e.Group);
        Assert.Equal("Map01", e.Map);
        Assert.Equal(87668.672, e.X);
        Assert.Equal(-24858.674, e.Y);
        Assert.Equal(26.16, e.Yaw);
        Assert.Empty(r.Issues);
    }

    /// <summary>[COORDLUA-CRLF-2026-12-30] What Cheat Engine's script editor copies, and every .CT it saves, ends its lines
    /// with CR LF.</summary>
    [Theory]
    [InlineData(false)]
    [InlineData(true)]
    public void Parse_reads_a_script_whose_lines_end_in_CRLF(bool asTableXml)
    {
        var script = CoordLibraryScriptGenerator.Generate(
            new[]
            {
                new CoordEntry { Uid = "a", Label = "One", Map = "M", X = 1, Y = 2, Z = 3 },
                new CoordEntry { Uid = "b", Label = "Two", Map = "M", X = 4, Y = 5, Z = 6 },
            }, CoordLibraryScriptGenerator.Flavour.Dll, 100, out _);
        if (asTableXml) script = CheatTableBuilder.WrapAaScriptXml("Coordinate Library", script);

        var r = CoordLuaParser.Parse(script.Replace("\r\n", "\n").Replace("\n", "\r\n"));

        Assert.Empty(r.Issues);
        Assert.Equal(new[] { "One", "Two" }, r.Entries.Select(e => e.Label));
    }

    [Fact]
    public void GenerateThenParse_IsLosslessAcrossTheHardCases()
    {
        var original = new[]
        {
            new CoordEntry { Uid="a", Label="it's here", Group="Fields", Map="Map01",
                             X=CoordPrecision.Round(67162.3984375), Y=-20380.643, Z=35.791,
                             Pitch=347.71, Yaw=31.98, Roll=0 },
            new CoordEntry { Uid="b", Label="bad ]==] label", Group="", Map="Map02" },
            new CoordEntry { Uid="c", Label="寶箱 3（上層）", Group="寶箱", Map="Map03",
                             X=-4096.5, Y=8192.25, Z=120, Yaw=180 },
            new CoordEntry { Uid="d", Label="back\\slash \"quoted\"", Group="G", Map="M" },
        };

        var script = CoordLibraryScriptGenerator.Generate(original, out _);
        var r = CoordLuaParser.Parse(script);

        Assert.Empty(r.Issues);
        Assert.Equal(original.Length, r.Entries.Count);
        foreach (var want in original)
        {
            var got = Assert.Single(r.Entries, e => e.Uid == want.Uid);
            Assert.Equal(want.Label, got.Label);
            Assert.Equal(want.Group, got.Group);
            Assert.Equal(want.Map, got.Map);
            Assert.Equal(want.X, got.X);
            Assert.Equal(want.Y, got.Y);
            Assert.Equal(want.Z, got.Z);
            Assert.Equal(want.Pitch, got.Pitch);
            Assert.Equal(want.Yaw, got.Yaw);
            Assert.Equal(want.Roll, got.Roll);
        }
    }

    [Fact]
    public void GenerateParseGenerate_IsByteIdentical()
    {
        var entries = new[]
        {
            new CoordEntry { Uid="a", Label="Chest 1", Group="Chest", Map="M", X=1.5, Yaw=90 },
            new CoordEntry { Uid="b", Label="it's ]==]", Group="", Map="M2" },
        };
        var first = CoordLibraryScriptGenerator.Generate(entries, out _);
        var second = CoordLibraryScriptGenerator.Generate(CoordLuaParser.Parse(first).Entries, out _);
        Assert.Equal(first, second);
    }

    // ── Hand-edit tolerance (why the format is named-field) ─────────────

    [Fact]
    public void Parse_ToleratesReorderedFields()
    {
        var r = CoordLuaParser.Parse(Wrap(
            "  { z=3, label='A', x=1, map='M', y=2, uid='u', group='G' },"));
        var e = Assert.Single(r.Entries);
        Assert.Equal("A", e.Label);
        Assert.Equal(1, e.X);
        Assert.Equal(3, e.Z);
    }

    [Fact]
    public void Parse_IgnoresUnknownKeysFromANewerBuild()
    {
        // Forward compatibility: a v1 build must not choke on a v2 field.
        var r = CoordLuaParser.Parse(Wrap(
            "  { uid='u', label='A', map='M', x=1, y=2, z=3, colour='red', icon=7 },"));
        Assert.Equal("A", Assert.Single(r.Entries).Label);
    }

    [Fact]
    public void Parse_ToleratesMissingSeparatingComma()
    {
        var r = CoordLuaParser.Parse(Wrap(
            "  { label='A', map='M', x=1, y=2, z=3 }\n  { label='B', map='M', x=4, y=5, z=6 }"));
        Assert.Equal(2, r.Entries.Count);
    }

    [Fact]
    public void Parse_ToleratesAnEntrySplitOverLines()
    {
        var r = CoordLuaParser.Parse(Wrap(
            "  {\n    label='A',\n    map='M',\n    x=1,\n    y=2,\n    z=3,\n  },"));
        Assert.Equal("A", Assert.Single(r.Entries).Label);
    }

    [Fact]
    public void Parse_SkipsACommentedOutEntry()
    {
        var r = CoordLuaParser.Parse(Wrap(
            "  { label='Real', map='M', x=1, y=2, z=3 },\n" +
            "  -- a note the user added\n"));
        Assert.Equal("Real", Assert.Single(r.Entries).Label);
    }

    [Fact]
    public void Parse_ToleratesArbitraryWhitespace()
    {
        var r = CoordLuaParser.Parse(
            "  --   @UE5CD:COORDS   v1  \nlocal   COORDS   =   {\n" +
            "  {  label = 'A' ,  map='M', x = 1 , y=2, z=3 }  ,\n}\n  -- @UE5CD:END  \n");
        Assert.Equal("A", Assert.Single(r.Entries).Label);
    }

    [Fact]
    public void Parse_AcceptsBothQuoteStyles()
    {
        // AOBMaker's parser silently IGNORES single-quoted values and falls back to a
        // default -- exactly the quiet wrong answer this format avoids.
        var r = CoordLuaParser.Parse(Wrap(
            "  { label=\"Double\", group='Single', map='M', x=1, y=2, z=3 },"));
        var e = Assert.Single(r.Entries);
        Assert.Equal("Double", e.Label);
        Assert.Equal("Single", e.Group);
    }

    [Fact]
    public void Parse_IdentifierLookbehindStopsKeyShadowing()
    {
        var r = CoordLuaParser.Parse(Wrap(
            "  { xlabel='WRONG', label='RIGHT', map='M', x=1, y=2, z=3 },"));
        Assert.Equal("RIGHT", Assert.Single(r.Entries).Label);
    }

    [Fact]
    public void Parse_BracesInsideAQuotedLabelDoNotSplitTheEntry()
    {
        var r = CoordLuaParser.Parse(Wrap(
            "  { label='a { b } c', map='M', x=1, y=2, z=3 },"));
        Assert.Equal("a { b } c", Assert.Single(r.Entries).Label);
    }

    [Fact]
    public void Parse_MissingOptionalRotationDefaultsToZero()
    {
        var r = CoordLuaParser.Parse(Wrap("  { label='A', map='M', x=1, y=2, z=3 },"));
        var e = Assert.Single(r.Entries);
        Assert.Equal(0, e.Pitch);
        Assert.Equal(0, e.Roll);
    }

    [Fact]
    public void Parse_AcceptsNegativeAndExponentNumbers()
    {
        var r = CoordLuaParser.Parse(Wrap(
            "  { label='A', map='M', x=-1.5, y=2e3, z=1.4210855e-14 },"));
        var e = Assert.Single(r.Entries);
        Assert.Equal(-1.5, e.X);
        Assert.Equal(2000, e.Y);
        Assert.Equal(0, e.Z);          // rounded to the canonical precision
    }

    // ── The four AOBMaker defects we do NOT inherit ─────────────────────

    [Fact]
    public void Parse_UnsupportedVersion_IsDistinguishableFromNoBlock()
    {
        // AOBMaker bakes the version into the marker literal, so a v2 block reads as
        // "no markers found" and the user thinks their paste was truncated.
        var r = CoordLuaParser.Parse(
            "-- @UE5CD:COORDS v99\nlocal COORDS = {\n" + OneEntry + "\n}\n-- @UE5CD:END\n");
        Assert.Empty(r.Entries);
        var issue = Assert.Single(r.Issues);
        Assert.Contains("newer UE5CEDumper", issue.Reason);
        Assert.Contains("v99", issue.Reason);
    }

    [Fact]
    public void Parse_NoBlock_SaysSoSpecifically()
    {
        var r = CoordLuaParser.Parse("[ENABLE]\n{$lua}\nprint('unrelated script')\n{$asm}\n");
        Assert.Empty(r.Entries);
        Assert.Contains(r.Issues, i => i.Reason.Contains("no '-- @UE5CD:COORDS v1' block"));
    }

    [Fact]
    public void Parse_MarkerInsideAStringLiteralIsNotMistakenForTheFence()
    {
        // AOBMaker matches markers with an unanchored IndexOf, so a marker mentioned
        // inside print("...") is treated as real. Ours must start a line.
        var r = CoordLuaParser.Parse(
            "print(\"-- @UE5CD:COORDS v1 is the marker\")\nprint(\"-- @UE5CD:END\")\n");
        Assert.Empty(r.Entries);
        Assert.Contains(r.Issues, i => i.Reason.Contains("no '-- @UE5CD:COORDS v1' block"));
    }

    [Fact]
    public void Parse_MissingEndFence_ReportsTruncation()
    {
        var r = CoordLuaParser.Parse("-- @UE5CD:COORDS v1\nlocal COORDS = {\n" + OneEntry + "\n}\n");
        Assert.Empty(r.Entries);
        Assert.Contains(r.Issues, i => i.Reason.Contains("not closed"));
    }

    [Fact]
    public void Parse_NeverFailsSilently()
    {
        // The single worst property of AOBMaker's parsers: null or an empty list, no
        // throw, no diagnostic, ever.
        foreach (var input in new[] { "", "   ", "garbage", "-- @UE5CD:COORDS v1\n-- @UE5CD:END\n" })
        {
            var r = CoordLuaParser.Parse(input);
            Assert.True(r.Issues.Count > 0, $"input {input.Length} chars produced no diagnostic");
        }
    }

    [Fact]
    public void Parse_BadNumber_IsReportedWithALineNumber()
    {
        var r = CoordLuaParser.Parse(
            "-- @UE5CD:COORDS v1\n" +
            "local COORDS = {\n" +
            "  { label='Good', map='M', x=1, y=2, z=3 },\n" +
            "  { label='Bad', map='M', x=oops, y=2, z=3 },\n" +
            "}\n-- @UE5CD:END\n");
        Assert.Equal("Good", Assert.Single(r.Entries).Label);
        var issue = Assert.Single(r.Issues);
        Assert.Equal("x", issue.Column);
        Assert.Equal(4, issue.Line);
    }

    [Fact]
    public void Parse_EntryWithNoLabel_IsReportedNotSilentlySkipped()
    {
        var r = CoordLuaParser.Parse(Wrap("  { uid='u', map='M', x=1, y=2, z=3 },"));
        Assert.Empty(r.Entries);
        Assert.Contains(r.Issues, i => i.Column == "label" && i.Reason.Contains("no label"));
    }

    // ── The .CT clipboard form ──────────────────────────────────────────

    [Fact]
    public void Parse_DecodesAllFiveXmlEntitiesFromAPastedCheatTable()
    {
        // CheatTableBuilder.EscapeXml escapes FIVE entities but
        // CeXmlExportService.ExtractAssemblerScript reverses only three, so a paste of
        // the clipboard .CT form would otherwise carry literal &apos; / &quot; text.
        var script = CoordLibraryScriptGenerator.Generate(
            new[] { new CoordEntry { Uid = "a", Label = "it's <hot> & \"loud\"", Map = "M" } },
            out _);
        var xml = CheatTableBuilder.WrapAaScriptXml("Teleport: Coordinate Library (picker)", script);

        var r = CoordLuaParser.Parse(xml);

        Assert.Equal("it's <hot> & \"loud\"", Assert.Single(r.Entries).Label);
    }

    [Fact]
    public void LooksLikeCheatTableXml_OnlyFiresOnTheXmlForm()
    {
        Assert.True(CoordLuaParser.LooksLikeCheatTableXml("<?xml version=\"1.0\"?><CheatTable/>"));
        Assert.True(CoordLuaParser.LooksLikeCheatTableXml("  <AssemblerScript>x</AssemblerScript>"));
        Assert.False(CoordLuaParser.LooksLikeCheatTableXml("-- @UE5CD:COORDS v1\nlocal COORDS = {}"));
    }

    [Fact]
    public void Parse_RawScriptKeepsALiteralEntityText()
    {
        // A label that genuinely contains the text "&lt;" must not be decoded when the
        // paste is a raw script rather than the XML form.
        var r = CoordLuaParser.Parse(Wrap("  { label='a &lt; b', map='M', x=1, y=2, z=3 },"));
        Assert.Equal("a &lt; b", Assert.Single(r.Entries).Label);
    }

    // ── Unescaping ──────────────────────────────────────────────────────

    [Theory]
    [InlineData(@"it\'s", "it's")]
    [InlineData(@"a\\b", @"a\b")]
    [InlineData(@"a\nb", "a\nb")]
    [InlineData(@"a\tb", "a\tb")]
    [InlineData(@"a\093b", "a]b")]        // the long-bracket-breaking decimal escape
    [InlineData("plain", "plain")]
    public void Unescape_ReversesTheSharedEscaper(string input, string expected)
        => Assert.Equal(expected, CoordLuaParser.Unescape(input));

    [Fact]
    public void Unescape_DecimalEscapeFollowedByADigitStaysSeparate()
    {
        // \093 then a literal '1' must not be read as \0931 (> 255).
        Assert.Equal("]1", CoordLuaParser.Unescape(@"\0931"));
    }

    [Fact]
    public void EscapeThenUnescape_RoundTrips()
    {
        foreach (var s in new[] { "it's", @"a\b", "a\tb", "]==]", "]]", "寶箱 \"3\"", "plain" })
            Assert.Equal(s, CoordLuaParser.Unescape(CeLuaHygiene.EscapeLuaString(s)));
    }

    // ── Brace scanning ──────────────────────────────────────────────────

    [Fact]
    public void ExtractBalanced_HandlesNesting()
        => Assert.Equal("a{b}c", CoordLuaParser.ExtractBalanced("{a{b}c}", 0));

    [Fact]
    public void ExtractBalanced_IgnoresBracesInsideStrings()
        => Assert.Equal("x='}'", CoordLuaParser.ExtractBalanced("{x='}'}", 0));

    [Fact]
    public void ExtractBalanced_UnbalancedReturnsNull()
        => Assert.Null(CoordLuaParser.ExtractBalanced("{a{b}", 0));

    [Fact]
    public void TopLevelBraceGroups_SplitsSiblingsOnly()
    {
        var groups = CoordLuaParser.TopLevelBraceGroups("{a},{b{c}},{d}").Select(g => g.Text).ToList();
        Assert.Equal(new[] { "a", "b{c}", "d" }, groups);
    }

    // ── [B21-CSV-QUOTE-HOLES] hole 3: keys are code, not text inside a literal or a comment ──
    //
    // A key lookup whose regex ran over the whole entry, literals included, would let a label reading
    // `Arena z=0 plane` set Z to 0 -- shown in the preview as a Changed row with a wrong coordinate --
    // and an unterminated string must not be quietly cut at the line end. The rule: an unpaired
    // quote stops the import with an error; nothing is repaired.

    [Fact]
    public void AKeyInsideALabel_IsNotReadAsThatField()
    {
        var r = CoordLuaParser.Parse(Wrap(
            "  { uid='a', label='Arena z=0 plane', group='x=9', map='M', x=1, y=2, z=35 },"));
        var e = Assert.Single(r.Entries);
        Assert.Equal("Arena z=0 plane", e.Label);
        Assert.Equal(1, e.X);
        Assert.Equal(35, e.Z);
        Assert.Empty(r.Issues);
    }

    [Fact]
    public void AKeyInsideAnotherString_IsNotReadAsTheLabel()
    {
        var r = CoordLuaParser.Parse(Wrap(
            "  { uid='a', group=\"label='Wrong'\", label='Right', map='M', x=1, y=2, z=3 },"));
        Assert.Equal("Right", Assert.Single(r.Entries).Label);
    }

    [Fact]
    public void AKeyInsideAComment_IsNotReadAsThatField()
    {
        var r = CoordLuaParser.Parse(Wrap(
            "  { uid='a', label='A', map='M', x=1, y=2, -- z=5 was the old floor\n    z=35 },"));
        Assert.Equal(35, Assert.Single(r.Entries).Z);
        Assert.Empty(r.Issues);
    }

    [Fact]
    public void AnApostropheInAComment_IsNotAnUnpairedQuote()
    {
        // The generator's own block carries "-- build's extra field"; a strict quote check that did
        // not know comments would refuse every generated script.
        var r = CoordLuaParser.Parse(Wrap("  -- don't edit uids\n" + OneEntry));
        Assert.Single(r.Entries);
        Assert.Empty(r.Issues);
    }

    [Fact]
    public void AStringThatNeverCloses_StopsTheImport()
    {
        var r = CoordLuaParser.Parse(Wrap(
            "  { uid='a', label='Arena, map='M', x=1, y=2, z=3 },\n" + OneEntry));
        Assert.Empty(r.Entries);
        var issue = Assert.Single(r.Issues);
        Assert.Equal(3, issue.Line);
        Assert.Contains("unpaired quote", issue.Reason, StringComparison.Ordinal);
        Assert.Contains("nothing was imported", issue.Reason, StringComparison.Ordinal);
    }

    [Fact]
    public void TheStopReason_NamesWhatIsUnclosed_Once()
    {
        // The reason names its cause once (never "unpaired quote: unpaired quote: ..."), and an unclosed --[[ is not
        // blamed on a quote ("fix the quote").
        var quote = Assert.Single(CoordLuaParser.Parse(Wrap(
            "  { uid='a', label='A, map='M', x=1, y=2, z=3 },")).Issues).Reason;
        Assert.DoesNotContain("unpaired quote: unpaired quote", quote, StringComparison.Ordinal);

        var bracket = CoordLuaParser.Parse(Wrap("  --[[ old rows\n" + OneEntry));
        Assert.Empty(bracket.Entries);
        var reason = Assert.Single(bracket.Issues).Reason;
        Assert.Contains("unclosed bracket", reason, StringComparison.Ordinal);
        Assert.DoesNotContain("quote", reason, StringComparison.Ordinal);
    }

    [Theory]
    [InlineData("label='Rock 'n' Roll', map='M'")]
    [InlineData("label=\"Say \"hi\" now\", map='M'")]
    [InlineData("label='Joe's', group='Bob's', map='M'")]
    public void AnEvenNumberOfStrayQuotes_StillStopsTheImport(string fields)
    {
        // Two stray quotes on one line pair with each other, so every string "closes" and a naive reader cuts the
        // label at the first one with no issue at all. Lua rejects these lines; so must the import.
        var r = CoordLuaParser.Parse(Wrap("  { uid='a', " + fields + ", x=1, y=2, z=3 },\n" + OneEntry));
        Assert.Empty(r.Entries);
        var issue = Assert.Single(r.Issues);
        Assert.Equal(3, issue.Line);
        Assert.Contains("unpaired quote", issue.Reason, StringComparison.Ordinal);
    }

    [Theory]
    [InlineData("label='It''s', group='Joe''s'")]
    [InlineData("label=\"Say \"\"hi\"\"\"")]
    [InlineData("label='The Smiths'''")]
    [InlineData("label='Joe' 's Bar'")]
    [InlineData("label='Joe'--[[c]]'s Bar'")]
    [InlineData("label='Fly 'speed=2' here'")]
    [InlineData("label='Spot 'x=5' left'")]
    [InlineData("label='Gate B'}''")]
    [InlineData("label='Gate B']''")]
    public void AStringBesideAnotherOrAfterAValue_StillStopsTheImport(string fields)
    {
        // Lua 5.4.6 refuses each line. A second string right after the first must be read, not skipped, and what comes
        // BEFORE a string is checked too: a stray pair whose middle reads as `key=value`, or begins with } or ], must
        // not pass as a label cut short.
        var r = CoordLuaParser.Parse(Wrap("  { uid='a', " + fields + ", map='M', x=1, y=2, z=3 },\n" + OneEntry));
        Assert.Empty(r.Entries);
        var issue = Assert.Single(r.Issues);
        Assert.Equal(3, issue.Line);
        Assert.Contains("unpaired quote", issue.Reason, StringComparison.Ordinal);
    }

    [Theory]
    [InlineData("label='Gate B'}, ''")]
    [InlineData("label='Gate B'}}")]
    [InlineData("label='Gate B'], ''")]
    [InlineData("label='Rock'], 'Roll'")]
    [InlineData("label='a';,'b'")]
    [InlineData("label='Spot 'map=' left'")]
    [InlineData("label='東京'タワー='x'")]
    public void AStrayPairThatEndsAnEntryOrMakesAKey_StillStopsTheImport(string fields)
    {
        // Lua 5.4.6 refuses every line. A stray } closes the entry early and the table with it, which would drop
        // 'Chest 1' without a word; a ] or a separator would let a positional string through; a stray pair whose
        // middle reads as `map=` gives a second map key (Lua keeps the last, a first-wins reader the first); and a
        // non-ASCII word is not a key.
        var r = CoordLuaParser.Parse(Wrap("  { uid='a', " + fields + ", map='M', x=1, y=2, z=3 },\n" + OneEntry));
        Assert.Empty(r.Entries);
        var issue = Assert.Single(r.Issues);
        Assert.Equal(3, issue.Line);
        Assert.Contains("nothing was imported", issue.Reason, StringComparison.Ordinal);
    }

    [Fact]
    public void AStrayQuoteThatCommentsOutABrace_IsNamedOnItsLine()
    {
        // The -- after the stray quote comments out the entry's }; the error names the edited line, not the COORDS
        // line ("braces are unbalanced").
        var r = CoordLuaParser.Parse(Wrap(OneEntry + "\n  { uid='a', label='Joe's -- best spot', map='M', x=1, y=2, z=3 },"));
        Assert.Empty(r.Entries);
        var issue = Assert.Single(r.Issues);
        Assert.Equal(4, issue.Line);
        Assert.Contains("unpaired quote", issue.Reason, StringComparison.Ordinal);
    }

    // ── The import reads Lua's grammar, not the characters beside each string ──
    //
    // Adjacency checks close one shape and open another: they refuse valid shapes and let stray-quote shapes import
    // silently. Each case below is decided by Lua itself, which these tests follow.

    [Theory]
    [InlineData("tags={'chest','rare'}")]
    [InlineData("data={ 1, 'two', true }")]
    [InlineData("deep={ list={'a', {'b'}} }")]
    [InlineData("m={ a='x'; 'y' }")]
    [InlineData("m={ ['a']\n = 1 }")]
    public void AnUnknownKeysNestedTable_MayHoldAnythingLuaAllows(string unknown)
    {
        var r = CoordLuaParser.Parse(Wrap("  { uid='a', label='Door', map='M', x=1, y=2, z=3, " + unknown + " },\n" + OneEntry));
        Assert.Empty(r.Issues);
        Assert.Equal(new[] { "a", "k3f9" }, r.Entries.Select(e => e.Uid));
    }

    [Fact]
    public void AnUnknownKey_MayComeBeforeTheKnownOnes()
    {
        var r = CoordLuaParser.Parse(Wrap("  { tags={'a'}, uid='a', label='Door', map='M', x=1, y=2, z=3 },"));
        Assert.Empty(r.Issues);
        Assert.Equal("Door", Assert.Single(r.Entries).Label);
    }

    [Theory]
    [InlineData("};")]
    [InlineData("} ; -- done")]
    [InlineData("}\n;")]
    public void ASemicolonMayEndTheCoordsStatement(string close)
    {
        var r = CoordLuaParser.Parse("-- @UE5CD:COORDS v1\nlocal COORDS = {\n" + OneEntry + "\n" + close + "\n-- @UE5CD:END\n");
        Assert.Empty(r.Issues);
        Assert.Single(r.Entries);
    }

    [Fact]
    public void AnEmptyTableWithASemicolon_IsStillTheEmptyList()
    {
        var r = CoordLuaParser.Parse("-- @UE5CD:COORDS v1\nlocal COORDS = {};\n-- @UE5CD:END\n");
        Assert.Equal("the coordinate list is empty", Assert.Single(r.Issues).Reason);
    }

    [Theory]
    [InlineData("label='Gate B'}}''")]
    [InlineData("label='C:\\'\\Games'")]
    [InlineData("label='Gate B']=''")]
    [InlineData("label='Bridge', east side = 'safe'")]
    [InlineData("label='Bridge',=' safe'")]
    [InlineData("label='Bridge',['safe'")]
    public void AStrayQuoteLuaRefuses_StopsTheImport(string fields)
    {
        var r = CoordLuaParser.Parse(Wrap("  { uid='a', " + fields + ", map='M', x=1, y=2, z=3 },\n" + OneEntry));
        Assert.Empty(r.Entries);
        var issue = Assert.Single(r.Issues);
        Assert.Equal(3, issue.Line);
        Assert.Contains("nothing was imported", issue.Reason, StringComparison.Ordinal);
    }

    [Fact]
    public void AStrayQuoteWhoseCommentSwallowsTheRestOfTheLine_IsNamedOnThatLine()
    {
        var r = CoordLuaParser.Parse(Wrap("  { uid='a', label='Bobs', -- spot', map='M', x=1, y=2, z=3 },\n" + OneEntry));
        Assert.Empty(r.Entries);
        Assert.Equal(3, Assert.Single(r.Issues).Line);
    }

    [Fact]
    public void AnEntryCutShortByACommentedOutBrace_IsReported_NotImportedAtTheOrigin()
    {
        // `'Gate B'}--'` ends the entry and comments out the rest of the line. With the documented missing-comma
        // tolerance between entries this is valid grammar here (Lua refuses it), so it cannot stop the import as a
        // quote fault -- but an entry with no coordinates is reported, never imported at (0,0,0).
        var r = CoordLuaParser.Parse(Wrap("  { uid='a', label='Gate B'}--', map='M', x=1, y=2, z=3 },\n" + OneEntry));
        Assert.Equal("k3f9", Assert.Single(r.Entries).Uid);
        Assert.Contains(r.Issues, i => i.Line == 3 && i.Column == "x");
    }

    // ── Corner cases, each decided against Lua ──

    [Theory]
    [InlineData("  '{ uid='b', label='B', group='Gr\\'p', map='M', x=1, y=2, z=3 },")]
    [InlineData("  ''{ uid='b', label='B', map='M', x=1, y=2, z=3 },")]
    public void AStrayQuoteStartingALine_IsNamedOnThatLine(string line)
    {
        // The fault stays on its own line even when its token begins one -- moving it to the previous line is a rule
        // meant only for a comment that swallows a separator.
        var r = CoordLuaParser.Parse(Wrap(OneEntry + "\n" + line));
        Assert.Empty(r.Entries);
        Assert.Equal(4, Assert.Single(r.Issues).Line);
    }

    [Theory]
    [InlineData("\\u{FFFFFFFF}")]
    [InlineData("\\u{80000000}")]
    [InlineData("\\u{D800}")]
    public void AUnicodeEscapeNoLabelCanHold_StopsTheImport_WithoutThrowing(string escape)
    {
        // \u{80000000}..\u{FFFFFFFF} overflow an int and must not throw out of Parse; a surrogate has its {hex}, so
        // it must not be refused as "needs {hex}".
        var r = CoordLuaParser.Parse(Wrap("  { uid='a', label='Code " + escape + "', map='M', x=1, y=2, z=3 },"));
        Assert.Empty(r.Entries);
        var issue = Assert.Single(r.Issues);
        Assert.Equal(3, issue.Line);
        Assert.DoesNotContain("needs {hex}", issue.Reason, StringComparison.Ordinal);
    }

    [Fact]
    public void ATableClosedEarly_ThenANameAndBalancedBraces_StillStopsTheImport()
    {
        // '}}' closes the entry and the table; `N{{` then reads as the start of a statement and keeps every brace
        // count non-negative, so brace counting alone would let the later entries vanish.
        var r = CoordLuaParser.Parse(Wrap(
            "  { uid='b', label=''}}N{{', group='Gr\\'p', map='M', x=1, y=2, z=3 },\n" + OneEntry));
        Assert.Empty(r.Entries);
        var issue = Assert.Single(r.Issues);
        Assert.Equal(3, issue.Line);
        Assert.Contains("nothing was imported", issue.Reason, StringComparison.Ordinal);
    }

    [Fact]
    public void AKnownKeyWhoseValueIsATable_IsNamedOnItsOwnLine()
    {
        // The opening quote of label='-- c' deleted: the comment eats the line and the NEXT entry becomes the
        // label's value, so the fault could surface lines later.
        var r = CoordLuaParser.Parse(Wrap(
            "  { uid='a', label=-- c', map='M', x=1, y=2, z=3 },\n" + OneEntry + "\n" + OneEntry.Replace("k3f9", "k3fa")));
        Assert.Empty(r.Entries);
        Assert.Equal(3, Assert.Single(r.Issues).Line);
    }

    [Fact]
    public void NestingDeeperThanLuaAllows_IsRefused_NotAStackOverflow()
    {
        // ReadValue / ReadAnyTable recurse once per level; without a limit, ~3000 levels kill the process.
        var deep = new string('{', 300) + new string('}', 300);
        var r = CoordLuaParser.Parse(Wrap("  { uid='a', label='A', map='M', x=1, y=2, z=3, extra=" + deep + " },"));
        Assert.Empty(r.Entries);
        Assert.Contains("deeper", Assert.Single(r.Issues).Reason, StringComparison.Ordinal);
    }

    [Theory]
    [InlineData("  { uid='a', label='A', map='M', x=1, y=2, z=3 ,\n")]
    [InlineData("  { uid='a', label='A', map='M', x=1, y=2, z=3\n")]
    public void AMissingClosingBrace_IsNamedAsABrace_NotAsAnUnescapedQuote(string open)
    {
        var r = CoordLuaParser.Parse(Wrap(open + OneEntry));
        Assert.Empty(r.Entries);
        var reason = Assert.Single(r.Issues).Reason;
        Assert.Contains("'}'", reason, StringComparison.Ordinal);
        Assert.DoesNotContain("not escaped", reason, StringComparison.Ordinal);
    }

    // ── The reference is CE's own Lua 5.3, not a system Lua 5.4 ──
    //
    // The decided shapes agree between Lua 5.4.6 and CE's lua53-64.dll (out/ce_lua53/lua53ce.exe) except where 5.3
    // and 5.4 differ, and there the lexer follows 5.3: 5.4's "a numeral touching a letter is malformed" rule does not
    // apply. 5.3 reads `5px` as the numeral 5, then the name px.

    [Fact]
    public void ANumeralTouchingAName_IsLexedAsCeLua53Does()
    {
        // 5.3: `x=5y=6` is 5, then y=6 -- the documented missing-comma shape. 5.4 calls `5y` malformed.
        var r = CoordLuaParser.Parse(Wrap("  { uid='a', label='A', map='M', x=5y=6, z=3 },"));
        Assert.Empty(r.Issues);
        var e = Assert.Single(r.Entries);
        Assert.Equal(5, e.X);
        Assert.Equal(6, e.Y);
    }

    [Fact]
    public void ANumeralWithAUnitSuffix_IsStillRefused_AsAMalformedNumber()
    {
        // 5.3 refuses `x=5px` too ("'}' expected near 'px'"); the reason names the numeral, not a quote.
        var r = CoordLuaParser.Parse(Wrap("  { uid='a', label='A', map='M', x=5px, y=2, z=3 },"));
        Assert.Empty(r.Entries);
        var reason = Assert.Single(r.Issues).Reason;
        Assert.Contains("'5px'", reason, StringComparison.Ordinal);
        Assert.DoesNotContain("quote", reason, StringComparison.Ordinal);
    }

    // ── Statements after the table, as CE's own Lua 5.3 reads them ──

    private static string WithTail(string zLine, string groupsLine = "local GROUPS = { 'Chest', }") =>
        "-- @UE5CD:COORDS v1\nlocal COORDS = {\n" + OneEntry + "\n}\n" + zLine + "\n" + groupsLine + "\n-- @UE5CD:END\n";

    [Theory]
    [InlineData("local Z _TOLERANCE = 2.5")]
    [InlineData("local Z_TOLERANCE = 2, 5")]
    [InlineData("local a, b = 1, 2")]
    public void AStatementAfterTheTableThatCeLuaAccepts_IsNotRefused(string zLine)
    {
        var r = CoordLuaParser.Parse(WithTail(zLine));
        Assert.Empty(r.Issues);
        Assert.Single(r.Entries);
    }

    [Theory]
    [InlineData("local Z_''TOLERANCE = 2.5", "local GROUPS = { 'Chest', }", 5)]
    [InlineData("local Z_TOLERANCE ; 2.5", "local GROUPS = { 'Chest', }", 5)]
    [InlineData("local Z_TOLERANCE = 2.5", "local GROUPS = { 'Chest',", 6)]
    public void AFaultAfterTheTable_IsNamedOnItsOwnLine_NotAsTheTableClosingEarly(string zLine, string groups, int line)
    {
        // A fault after the table is named where it is, not at the table's closing brace as "closes before its last
        // entry".
        var r = CoordLuaParser.Parse(WithTail(zLine, groups));
        Assert.Empty(r.Entries);
        var issue = Assert.Single(r.Issues);
        Assert.Equal(line, issue.Line);
        Assert.DoesNotContain("closes before its last entry", issue.Reason, StringComparison.Ordinal);
    }

    // ── Faults in the tail, as CE's Lua 5.3 reads them ──

    [Theory]
    [InlineData("-- note\n-- more\n''local Z_TOLERANCE = 2.5", "local GROUPS = { 'Chest', }", 7)]
    [InlineData("local Z_TOLERANCE = 2.5}", "local GROUPS = { 'Chest', }", 5)]
    [InlineData("local Z_TOLERANCE = 2.5", "--local GROUPS = {\n  'Chest',\n}", 7)]
    [InlineData("local Z_TOLERANCE = 2.5 2", "local HOME = { x = 0, y = 0, z = 100 }", 5)]
    public void ATailFault_IsNamedOnItsOwnLine_WhateverElseTheTailHolds(string zLines, string groups, int line)
    {
        // A comment the generator writes after the table must not move a tail fault onto the table's '}' line, and a
        // '}' or an entry-shaped table anywhere in the tail must not turn it into "closes before its last entry".
        var r = CoordLuaParser.Parse(WithTail(zLines, groups));
        Assert.Empty(r.Entries);
        var issue = Assert.Single(r.Issues);
        Assert.Equal(line, issue.Line);
        Assert.DoesNotContain("closes before its last entry", issue.Reason, StringComparison.Ordinal);
    }

    [Theory]
    [InlineData("local Z_TOLERANCE =", "", 5)]
    [InlineData("local Z_TOLERANCE = 2.5", "local GROUPS = {\n  'Chest',\n},", 8)]
    public void ATailStatementThatEndsWithoutItsValue_IsNotCalledAnUnclosedTable(string zLine, string groups, int line)
    {
        var r = CoordLuaParser.Parse(WithTail(zLine, groups));
        Assert.Empty(r.Entries);
        var issue = Assert.Single(r.Issues);
        Assert.Equal(line, issue.Line);
        Assert.Contains("without", issue.Reason, StringComparison.Ordinal);
    }

    [Fact]
    public void AnExtraBraceAtTheEndOfAnEntryLine_IsStillATableClosedEarly()
    {
        // The table closes at the end of line 3; the next entry, on its own line, is what it left behind.
        var r = CoordLuaParser.Parse("-- @UE5CD:COORDS v1\nlocal COORDS = {\n  { uid='a', label='A', map='M', x=1, y=2, z=3 }}\n" +
                                     OneEntry + "\n}\n-- @UE5CD:END\n");
        Assert.Empty(r.Entries);
        var issue = Assert.Single(r.Issues);
        Assert.Equal(3, issue.Line);
        Assert.Contains("closes before its last entry", issue.Reason, StringComparison.Ordinal);
    }

    // ── More corner cases, as CE's Lua 5.3 reads them ──

    [Theory]
    [InlineData("''local COORDS = {")]
    [InlineData("'--' Edit the rows below\nlocal COORDS = {")]
    [InlineData("'-- build's extra field will not break an older one\nlocal COORDS = {")]
    [InlineData("'x'\nlocal COORDS = {")]
    [InlineData("{local COORDS = {")]
    public void AStrayQuoteOrBraceAboveTheTable_StopsTheImport(string head)
    {
        // What lies between the start fence and `local COORDS = {` is read too: a stray quote pair there -- one
        // stray ' before the generator's own "-- build's extra field" line is enough -- must stop the import.
        var r = CoordLuaParser.Parse("-- @UE5CD:COORDS v1\n" + head + "\n" + OneEntry + "\n}\n-- @UE5CD:END\n");
        Assert.Empty(r.Entries);
        Assert.Contains("nothing was imported", Assert.Single(r.Issues).Reason, StringComparison.Ordinal);
    }

    [Fact]
    public void AnAssignmentAboveTheTable_IsStillRead()
    {
        var r = CoordLuaParser.Parse("-- @UE5CD:COORDS v1\n-- a note\nlocal VERSION = 1\nlocal COORDS = {\n" + OneEntry + "\n}\n-- @UE5CD:END\n");
        Assert.Empty(r.Issues);
        Assert.Single(r.Entries);
    }

    [Fact]
    public void AUnicodeEscapeWithLeadingZeros_IsReadAsCeLua53Does()
    {
        var r = CoordLuaParser.Parse(Wrap("  { uid='a', label='x\\u{00000000000000041}', map='M', x=1, y=2, z=3 },"));
        Assert.Empty(r.Issues);
        Assert.Equal("xA", Assert.Single(r.Entries).Label);
    }

    [Fact]
    public void ZEscape_SkipsOnlyTheWhitespaceCeLua53Skips()
    {
        // 5.3's \z skips C isspace only; a no-break space after it stays in the string.
        var r = CoordLuaParser.Parse(Wrap("  { uid='a', label='a\\z b', map='M', x=1, y=2, z=3 },"));
        Assert.Equal("a b", Assert.Single(r.Entries).Label);
    }

    [Theory]
    [InlineData("  { uid='b', label='B', map='M', x=1, y=2, z=3 -- },\n}\n-- a note\nlocal Z_TOLERANCE = 0", 7)]
    [InlineData("  { uid='b', label='B', map='M', x=1, y=2, z=3 },\n-- a note\nlocal Z_TOLERANCE = 0", 6)]
    public void ATableLeftUnclosedBeforeTheNextStatement_IsNamedOnThatStatement(string rest, int line)
    {
        // CE names the statement the table runs into; so does the parser, not a line nearby with a stray-quote
        // reason.
        var r = CoordLuaParser.Parse("-- @UE5CD:COORDS v1\nlocal COORDS = {\n" + OneEntry + "\n" + rest + "\n-- @UE5CD:END\n");
        Assert.Empty(r.Entries);
        var issue = Assert.Single(r.Issues);
        Assert.Equal(line, issue.Line);
        Assert.Contains("not closed", issue.Reason, StringComparison.Ordinal);
    }

    [Fact]
    public void AStrayOpeningBrace_IsNotBlamedOnTheEntryBefore()
    {
        // The reason must not blame "the entry before it", which is complete or does not exist; the '{' itself may be
        // stray.
        var r = CoordLuaParser.Parse(Wrap("  {{ uid='a', label='A', map='M', x=1, y=2, z=3 },"));
        Assert.Empty(r.Entries);
        Assert.Contains("that '{' is stray", Assert.Single(r.Issues).Reason, StringComparison.Ordinal);
    }

    [Fact]
    public void NestedTablesAndBracketKeys_AreNotMistakenForStrayQuotes()
    {
        // The controls: an unknown key from a newer build may hold a nested table (its own keys may repeat), and a
        // bracket key is not this format's but is not a stray quote either.
        var r = CoordLuaParser.Parse(Wrap(
            "  { uid='a', label='A', map='M', x=1, y=2, z=3, extra={ k=1, k=2, name='n' } },\n" +
            "  { uid='b', ['label']='B', map='M', x=1, y=2, z=3 },"));
        Assert.Equal("A", Assert.Single(r.Entries).Label);
        Assert.Equal("no label field", Assert.Single(r.Issues).Reason);
    }

    [Fact]
    public void WhatMayFollowAString_StillCoversTheToleratedShapes()
    {
        // The controls: a missing comma (the next key follows), a semicolon separator, the last field before the
        // brace, and a line break before the next key.
        var r = CoordLuaParser.Parse(Wrap(
            "  { uid='a' label='A'; map='M'\n    group='G' x=1, y=2, z=3 },\n  { label='B', x=1, y=2, z=3, map='M' },"));
        Assert.Equal(2, r.Entries.Count);
        Assert.Empty(r.Issues);
    }

    [Fact]
    public void AnUnpairedQuoteInTheLastEntry_StillImportsNothing()
    {
        var r = CoordLuaParser.Parse(Wrap(OneEntry + "\n  { uid='b', label=\"B, map='M', x=1, y=2, z=3 },"));
        Assert.Empty(r.Entries);
        Assert.Contains("unpaired quote", Assert.Single(r.Issues).Reason, StringComparison.Ordinal);
    }
}

/// <summary>Runs alone, after the parallel batch: inside it, thousands of other tests can stretch a 0.1 s parse many
/// times over, so a wall-clock bound there measures the machine, not the parser.</summary>
[CollectionDefinition(nameof(CoordLuaParserScaleCollection), DisableParallelization = true)]
public class CoordLuaParserScaleCollection { }

[Collection(nameof(CoordLuaParserScaleCollection))]
public class CoordLuaParserScaleTests
{
    [Fact]
    public void ALargeLibrary_ParsesInLinearTime()
    {
        // Counting each entry's line number from the start of the text is quadratic: 20,000 entries then take several
        // times the bound on the UI thread. Linear, they take ~0.1 s, so a 3 s bound fails the quadratic count and
        // leaves a slow machine 30x headroom.
        var script = CoordLibraryScriptGenerator.Generate(Enumerable.Range(0, 20_000).Select(i =>
            new CoordEntry { Uid = "u" + i, Label = "Label " + i, Group = "G", Map = "M", X = i, Y = -i, Z = 1 }).ToList(),
            out _);
        var sw = System.Diagnostics.Stopwatch.StartNew();
        var r = CoordLuaParser.Parse(script);
        sw.Stop();
        Assert.Equal(20_000, r.Entries.Count);
        Assert.True(sw.Elapsed < TimeSpan.FromSeconds(3), $"20,000 entries took {sw.Elapsed.TotalSeconds:F1} s");
    }
}
