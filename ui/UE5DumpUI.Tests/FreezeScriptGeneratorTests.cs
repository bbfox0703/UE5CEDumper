using System.Linq;
using UE5DumpUI.Models;
using UE5DumpUI.Services;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// Tests for <see cref="FreezeScriptGenerator"/>.
///
/// Exercise four axes:
/// 1. Type mapping (UE -> helper) covers every numeric + bool case.
/// 2. Lua escaping survives single-quote / backslash / newline.
/// 3. The rendered script includes (a) the helper-file lookup, (b) a
///    CFG block with className/offset/type/value embedded literally,
///    (c) start() in ENABLE and stop() in DISABLE.
/// 4. Embedded helper resource is reachable from the assembly manifest
///    (catches packaging drift).
/// </summary>
public class FreezeScriptGeneratorTests
{
    // [SCRIPT-NAME-PERCENT-2026-12-29] The line runs after the freeze has started: an error there leaves CE's row unticked
    // over a freeze that nothing can stop.
    [Fact]
    public void AnEmittedNameIsNeverPartOfAFormatString()
    {
        string script = FreezeScriptGenerator.Generate(new FreezeScriptParams
        {
            ClassName = "BP_Hero_C", PropertyName = "Crit%d", PropertyOffset = 0x10, UeTypeName = "FloatProperty",
            PropertySize = 4, BoolFieldMask = 0, BoolNative = false, ValueLiteral = "1.0",
        });
        Assert.Contains("Crit%d", script);
        Assert.DoesNotMatch(@"string\.format\('[^']*Crit%d", script);
    }

    [Theory]
    [InlineData("BoolProperty",    "bool")]
    [InlineData("ByteProperty",    "uint8")]
    [InlineData("Int8Property",    "int8")]
    [InlineData("Int16Property",   "int16")]
    [InlineData("UInt16Property",  "uint16")]
    [InlineData("IntProperty",     "int32")]
    [InlineData("UInt32Property",  "uint32")]
    [InlineData("EnumProperty",    "int32")]
    [InlineData("Int64Property",   "int64")]
    [InlineData("UInt64Property",  "uint64")]
    [InlineData("FloatProperty",   "float")]
    [InlineData("DoubleProperty",  "double")]
    public void MapToHelperType_KnownTypes_MapsCorrectly(string ue, string expected)
    {
        Assert.Equal(expected, FreezeScriptGenerator.MapToHelperType(ue));
        Assert.True(FreezeScriptGenerator.IsTypeSupported(ue));
    }

    [Theory]
    [InlineData("StructProperty")]
    [InlineData("ObjectProperty")]
    [InlineData("ArrayProperty")]
    [InlineData("StrProperty")]
    [InlineData("NameProperty")]
    [InlineData("UnknownProperty")]
    public void MapToHelperType_UnsupportedTypes_ReturnsEmpty(string ue)
    {
        Assert.Equal("", FreezeScriptGenerator.MapToHelperType(ue));
        Assert.False(FreezeScriptGenerator.IsTypeSupported(ue));
    }

    // ==================================================================
    // An EnumProperty's width comes from the ENGINE.
    //
    // A mapping that answers "int32" for every enum would make freezing the
    // dominant UE shape (`enum class E : uint8`) emit a 4-byte
    // writeInteger over a 1-byte field — destroying the three bytes after
    // it, 20 times a second, for as long as the freeze is active.
    // ==================================================================

    [Theory]
    [InlineData(1, "uint8")]
    [InlineData(2, "uint16")]
    [InlineData(4, "int32")]
    [InlineData(8, "int64")]
    [InlineData(0, "int32")]   // unreported (older DLL) → legacy default
    [InlineData(3, "int32")]   // nonsense width → legacy default, never a partial write
    [InlineData(-1, "int32")]
    public void HelperTypeForSize_PicksWriterByWidth(int size, string expected)
    {
        Assert.Equal(expected, FreezeScriptGenerator.HelperTypeForSize(size));
    }

    [Theory]
    [InlineData(1, "uint8")]
    [InlineData(2, "uint16")]
    [InlineData(4, "int32")]
    [InlineData(8, "int64")]
    [InlineData(0, "int32")]
    public void MapToHelperType_EnumProperty_FollowsReportedSize(int size, string expected)
    {
        Assert.Equal(expected, FreezeScriptGenerator.MapToHelperType("EnumProperty", size));
        // Supported at every width — the gate is a property of the TYPE.
        Assert.True(FreezeScriptGenerator.IsTypeSupported("EnumProperty"));
    }

    [Theory]
    // Every type whose width its NAME already fixes must ignore the size argument —
    // a bogus/missing size from the wire must not turn a float into a byte. Only
    // EnumProperty is width-ambiguous, so only EnumProperty consults it.
    [InlineData("BoolProperty",   "bool")]
    [InlineData("ByteProperty",   "uint8")]
    [InlineData("Int8Property",   "int8")]
    [InlineData("Int16Property",  "int16")]
    [InlineData("IntProperty",    "int32")]
    [InlineData("Int64Property",  "int64")]
    [InlineData("UInt64Property", "uint64")]
    [InlineData("FloatProperty",  "float")]
    [InlineData("DoubleProperty", "double")]
    public void MapToHelperType_NonEnumTypes_IgnoreReportedSize(string ue, string expected)
    {
        foreach (var size in new[] { 0, 1, 2, 4, 8, 99 })
            Assert.Equal(expected, FreezeScriptGenerator.MapToHelperType(ue, size));
    }

    [Fact]
    public void MapToHelperType_SizelessOverload_MatchesSizeZero()
    {
        // The 1-arg form is what IsTypeSupported and the row gates call. It must be
        // exactly the legacy behaviour, not a second table that can drift.
        foreach (var ue in new[]
                 {
                     "BoolProperty", "ByteProperty", "Int8Property", "Int16Property",
                     "UInt16Property", "IntProperty", "UInt32Property", "EnumProperty",
                     "Int64Property", "UInt64Property", "FloatProperty", "DoubleProperty",
                     "StructProperty", "NopeProperty",
                 })
        {
            Assert.Equal(FreezeScriptGenerator.MapToHelperType(ue, 0),
                         FreezeScriptGenerator.MapToHelperType(ue));
        }
    }

    [Fact]
    public void Generate_OneByteEnum_EmitsUint8NotInt32()
    {
        var p = new FreezeScriptParams
        {
            ClassName      = "ABP_Player_C",
            PropertyName   = "CurrentStance",
            PropertyOffset = 0x2C1,
            UeTypeName     = "EnumProperty",
            PropertySize   = 1,
            BoolFieldMask  = 0,
            BoolNative     = false,
            ValueLiteral   = "3",
        };

        var script = FreezeScriptGenerator.Generate(p);

        Assert.Contains("valueType          = 'uint8',", script);
        // The hazard verbatim: a 4-byte writer aimed at a 1-byte field.
        Assert.DoesNotContain("valueType          = 'int32',", script);
    }

    [Theory]
    [InlineData(1, "uint8")]
    [InlineData(2, "uint16")]
    [InlineData(4, "int32")]
    [InlineData(8, "int64")]
    public void Generate_Enum_CfgValueTypeAlwaysMatchesTheMapping(int size, string expected)
    {
        var p = new FreezeScriptParams
        {
            ClassName      = "AFoo",
            PropertyName   = "Bar",
            PropertyOffset = 0x10,
            UeTypeName     = "EnumProperty",
            PropertySize   = size,
            BoolFieldMask  = 0,
            BoolNative     = false,
            ValueLiteral   = "0",
        };

        var script = FreezeScriptGenerator.Generate(p);

        Assert.Equal(expected, FreezeScriptGenerator.MapToHelperType("EnumProperty", size));
        Assert.Contains($"valueType          = '{expected}',", script);
        // The debug line names the same type — the CFG and the log must not disagree
        // about what is being written (report and reality must not be computed by
        // different code paths).
        Assert.Contains($"({expected}@0x10)", script);
    }

    [Theory]
    [InlineData("plain",          "plain")]
    [InlineData(@"back\slash",    @"back\\slash")]
    [InlineData("with'quote",     @"with\'quote")]
    [InlineData("line\nbreak",    @"line\nbreak")]
    [InlineData("carriage\rret",  @"carriage\rret")]
    [InlineData("tab\there",      @"tab\there")]
    public void EscapeLua_HandlesSpecialChars(string input, string expected)
    {
        Assert.Equal(expected, FreezeScriptGenerator.EscapeLua(input));
    }

    [Fact]
    public void Generate_FloatProperty_ProducesExpectedSections()
    {
        var p = new FreezeScriptParams
        {
            ClassName      = "BP_Teammate_C",
            PropertyName   = "CurrentHealth",
            PropertyOffset = 0x4F8,
            UeTypeName     = "FloatProperty",
            PropertySize   = 4,
            BoolFieldMask  = 0,
            BoolNative     = false,
            ValueLiteral   = "9999.0",
        };

        var script = FreezeScriptGenerator.Generate(p);

        // [ENABLE] / [DISABLE] block structure
        Assert.Contains("[ENABLE]", script);
        Assert.Contains("[DISABLE]", script);

        // Helper file lookup (no filesystem fallback)
        Assert.Contains("findTableFile('ue5_freeze_helper.lua')", script);

        // CFG block fields literal
        Assert.Contains("className          = 'BP_Teammate_C',", script);
        Assert.Contains("propOffset         = 0x4F8,", script);
        Assert.Contains("valueType          = 'float',", script);
        Assert.Contains("value              = 9999.0,", script);

        // Start in ENABLE, stop in DISABLE -- handles tracked in a shared
        // keyed table so multiple Freeze scripts don't clobber each other.
        var enableIdx = script.IndexOf("[ENABLE]");
        var disableIdx = script.IndexOf("[DISABLE]");
        Assert.True(enableIdx < disableIdx);
        var enableBlock = script.Substring(enableIdx, disableIdx - enableIdx);
        var disableBlock = script.Substring(disableIdx);
        Assert.Contains("handleOrErr.start", enableBlock);
        Assert.Contains("h.stop", disableBlock);
        // Per-script key includes the class + prop + offset
        Assert.Contains("(tostring(CFG.className) .. '::CurrentHealth@0x4F8')", script);
        // Shared global table -- avoids one script's [DISABLE] killing another's handle
        Assert.Contains("_ue5_freeze_handles", script);
    }

    [Fact]
    public void Generate_BoolProperty_EmitsBoolHelperType()
    {
        var p = new FreezeScriptParams
        {
            ClassName      = "PlayerCharacter",
            PropertyName   = "bCanBeDamaged",
            PropertyOffset = 0x328,
            UeTypeName     = "BoolProperty",
            PropertySize   = 1,
            BoolFieldMask  = 0,
            BoolNative     = true,  // the DLL's bool_native: owns its whole byte
            ValueLiteral   = "false",
        };

        var script = FreezeScriptGenerator.Generate(p);

        Assert.Contains("valueType          = 'bool',", script);
        Assert.Contains("value              = false,", script);
        // A native bool owns its whole byte, so NO mask must be emitted —
        // emitting one would make the helper touch a single bit of a byte
        // that is entirely this property's.
        Assert.DoesNotContain("boolMask", script);
    }

    // ── packed bitfield bools ────────────────────────────────────────────
    //
    // UE packs `uint8 bFoo:1` bools eight to a byte. A freeze pipeline that
    // drops the FBoolProperty FieldMask makes the helper stamp the whole
    // byte ~16x/sec: up to 7 sibling bools clobbered, and — whenever the mask
    // is not 0x01 — the intended bool never set at all (writing 1 sets bit 0),
    // so the feature silently no-ops WHILE corrupting its neighbours.

    [Theory]
    [InlineData(0x01)]
    [InlineData(0x02)]
    [InlineData(0x04)]
    [InlineData(0x08)]
    [InlineData(0x10)]
    [InlineData(0x20)]
    [InlineData(0x40)]
    [InlineData(0x80)]
    public void Generate_PackedBoolMask_EmitsBoolMaskIntoCfg(int mask)
    {
        var p = new FreezeScriptParams
        {
            ClassName      = "PlayerCharacter",
            PropertyName   = "bIsInvulnerable",
            PropertyOffset = 0x328,
            UeTypeName     = "BoolProperty",
            PropertySize   = 1,
            BoolFieldMask  = mask,
            BoolNative     = false,
            ValueLiteral   = "true",
        };

        var script = FreezeScriptGenerator.Generate(p);

        Assert.Contains($"boolMask           = 0x{mask:X2},", script);
    }

    [Theory]
    // 0 = the DLL reported no mask (native bool, or a DLL that does not send one).
    [InlineData(0)]
    // 0xFF = UE's OWN native-bool marker: SetBoolSize writes FieldMask = 255
    // when bIsNativeBool. Treating it as a bit mask would write bit 0..7 of a
    // byte the property already owns outright.
    [InlineData(0xFF)]
    // Multi-bit values are not a shape UE produces for a single bool; ORing
    // them in would set bits belonging to nobody.
    [InlineData(0x03)]
    [InlineData(0x05)]
    [InlineData(0x81)]
    // Defensive: a negative can only arrive from a corrupt wire value.
    [InlineData(-1)]
    public void Generate_NonPackedBoolMask_OmitsBoolMask(int mask)
    {
        // A NATIVE bool (the DLL said bool_native) keeps the whole-byte write whatever mask rides
        // along. Without bool_native these same masks are refused -- see the theory below.
        var p = new FreezeScriptParams
        {
            ClassName      = "PlayerCharacter",
            PropertyName   = "bCanBeDamaged",
            PropertyOffset = 0x328,
            UeTypeName     = "BoolProperty",
            PropertySize   = 1,
            BoolFieldMask  = mask,
            BoolNative     = true,
            ValueLiteral   = "false",
        };

        var script = FreezeScriptGenerator.Generate(p);

        Assert.DoesNotContain("boolMask", script);
    }

    // ── [BOOL-NATIVE-SEARCH]: no single-bit mask AND no bool_native = an UNRESOLVED layout ──────
    //
    // The probe missed, so the byte may hold up to 8 packed bools. A whole-byte freeze stamps 0x01 / 0x00
    // over the siblings ~20x/sec (the packed-bitfield corruption above) and never sets the intended bit
    // unless it is bit 0.
    // The generator is the last line of defence behind the two callers' own refusals: it throws.

    [Theory]
    [InlineData(0)]
    [InlineData(0xFF)]
    [InlineData(0x03)]
    [InlineData(0x81)]
    [InlineData(-1)]
    public void Generate_BoolNeitherNativeNorSingleBit_Refuses(int mask)
    {
        var p = new FreezeScriptParams
        {
            ClassName      = "PlayerCharacter",
            PropertyName   = "bIsInvulnerable",
            PropertyOffset = 0x328,
            UeTypeName     = "BoolProperty",
            PropertySize   = 1,
            BoolFieldMask  = mask,
            BoolNative     = false,
            ValueLiteral   = "true",
        };

        var ex = Assert.Throws<System.ArgumentException>(() => FreezeScriptGenerator.Generate(p));
        Assert.Contains("bIsInvulnerable", ex.Message);
    }

    [Fact]
    public void Generate_NonBoolType_NeverEmitsBoolMask()
    {
        // The mask is meaningless off a BoolProperty. A row carrying a stale
        // one must not turn an int freeze into a bit write — the CFG guard is
        // on the resolved helper type, not just on the mask value.
        var p = new FreezeScriptParams
        {
            ClassName      = "Foo",
            PropertyName   = "Count",
            PropertyOffset = 0x10,
            UeTypeName     = "IntProperty",
            PropertySize   = 4,
            BoolFieldMask  = 0x04,
            BoolNative     = false,
            ValueLiteral   = "42",
        };

        var script = FreezeScriptGenerator.Generate(p);

        Assert.Contains("valueType          = 'int32',", script);
        Assert.DoesNotContain("boolMask", script);
    }

    [Theory]
    [InlineData(0x01, true)]
    [InlineData(0x02, true)]
    [InlineData(0x80, true)]
    [InlineData(0x00, false)]   // no mask reported
    [InlineData(0xFF, false)]   // UE's native-bool marker
    [InlineData(0x03, false)]   // two bits
    [InlineData(0x100, false)]  // outside a byte
    [InlineData(-2, false)]
    public void IsPackedBoolMask_AcceptsOnlySingleBitsInAByte(int mask, bool expected)
        => Assert.Equal(expected, FreezeScriptGenerator.IsPackedBoolMask(mask));

    [Fact]
    public void FreezeHelper_WriteBool_HonoursTheMaskItIsGiven()
    {
        // The generator emitting `boolMask` is only half the job — the helper
        // has to ACT on it. This pins the helper source, because nothing else
        // in the suite executes Lua: the byte-stamping write must be reachable
        // ONLY when no packed mask was supplied.
        var lua = FreezeHelperLuaResource.Read();

        // The mask reaches the writer (tick passes it as the 3rd argument).
        Assert.Contains("w(addr + offset, value, mask)", lua);
        Assert.Contains("handle.cfg.boolMask", lua);

        // Read-modify-write of a single bit, arithmetic-only because CE's Lua
        // has no bAnd/bOr/bNot (same idiom as UE5T_setbit).
        Assert.Contains("isPackedBoolMask(mask)", lua);
        Assert.Contains("math.floor(b / mask) % 2", lua);

        // The 0/0xFF exclusions live in the helper too, not only in C#.
        Assert.Contains("BOOL_BIT_MASKS", lua);
        Assert.DoesNotContain("[255]", lua);
        Assert.DoesNotContain("[0] =", lua);

        // No comment may document whole-byte stamping as intended behaviour: a
        // comment like that is how such a defect hides in plain sight.
        Assert.DoesNotContain("We do NOT support packed bitfield bools", lua);
    }

    // ── recycled slots and a cache kept forever ──────────────────────────────
    //
    // The behaviour of these two is covered properly by scripts/tests/
    // freeze_helper_test.lua, which EXECUTES the helper against stubbed CE
    // globals. CI has no Lua interpreter, so these source-level assertions are
    // the tripwire: they cannot prove the guard works, only that nobody deleted
    // it. Run the Lua harness after touching the helper.

    [Fact]
    public void FreezeHelper_TickGuardsOnClassIdentity_NotJustTheVtable()
    {
        var lua = FreezeHelperLuaResource.Read();

        // The witness travels from the mailbox into the handle...
        Assert.Contains("OFF_INSTANCE", lua);
        Assert.Contains("OFF_UFUNC", lua);
        Assert.Contains("handle._classPtr", lua);

        // ...and the tick compares the object's live ClassPrivate against it. The
        // witness is per-ENTRY in derived scope and page-wide in exact scope, so
        // the comparison reads `want` — resolved from clsOf[i] or cPtr — rather than
        // cPtr directly. The line that matters is that a compare still gates the write.
        Assert.Contains("local want = clsOf and clsOf[i] or cPtr", lua);
        Assert.Contains("readQword(addr + cOff) == want", lua);

        // A guard that tests only "is qword 0 non-zero" is passed by a recycled
        // or pooled block, which holds old bytes or a free-list link. That test
        // survives ONLY as the no-witness fallback, so its bare form must not
        // gate the write.
        Assert.DoesNotContain("local vt = readQword(addr)\n        if vt and vt ~= 0 then", lua);
    }

    [Fact]
    public void FreezeHelper_PersistentRescanFailure_StopsWritingAndSurfaces()
    {
        var lua = FreezeHelperLuaResource.Read();

        // A bounded failure streak, not "keep the stale cache forever".
        Assert.Contains("MAX_FAIL_STREAK", lua);
        Assert.Contains("handle._failStreak", lua);
        Assert.Contains("handle._abandoned", lua);

        // _lastError needs a reader, or the failure reaches no one. Both
        // accessors are the readers.
        Assert.Contains("handle.lastError = function()", lua);
        Assert.Contains("handle.isAbandoned = function()", lua);
    }

    [Fact]
    public void FreezeHelper_BakesTheSameContractVersionAsTheGenerator()
    {
        // The helper is a hand-maintained table file carrying its OWN copy of the
        // contract number, so it can drift from the DLL/C# pair that
        // check_mailbox_contract.py keeps in step. It reads the contract-2
        // identity witness, so a helper stuck at 1 would run happily against a
        // DLL that never fills those fields.
        var lua = FreezeHelperLuaResource.Read();

        Assert.Contains(
            $"local UE5_SCRIPT_CONTRACT = {CeMailboxLayout.ContractVersion}", lua);
    }

    // ==================================================================
    // A freeze that applied NOTHING must not report a clean success.
    //
    // `pcall` answers "did Lua raise", never "did anything get frozen", and
    // no mailbox failure can raise (they are all caught inside the helper's
    // own pcall). So a bare `pcall(handleOrErr.start)` is true for a DLL
    // that is not injected, a contract mismatch, and a stale mailbox alike
    // — and the generator would auto-close the Lua window over a CE record
    // left ticked. start() returns (ok, err, count).
    // ==================================================================

    /// <summary>
    /// Every runtime message about SCOPE must read <c>CFG.className</c>, never the name baked
    /// in at generation time.
    ///
    /// <para><b>Why this is not pedantry.</b> The script and the Freeze dialog both TELL the
    /// user to edit <c>className</c> in the CFG block to narrow the scope — the cap message
    /// says so in as many words. A message that reads the baked name names the class the
    /// user just replaced: with the CFG pointed at a class that does not exist, the BEHAVIOUR
    /// follows the CFG (armed, 0 instances) while the line reads <c>no live instances of
    /// DumperTestActor</c> — a class with plenty of them. The report and the reality must come
    /// from one source. <c>[FREEZECFGNAME-2026-08-22]</c></para>
    ///
    /// <para>The CFG line itself is the control: the literal belongs THERE and nowhere else,
    /// so a fix that simply deleted the name everywhere would fail this test.</para>
    ///
    /// <para>⚠ <c>[DISABLE]</c> is deliberately not covered — it is a separate Lua chunk with
    /// no <c>CFG</c> in scope, and its Stopped line is dbg-gated.</para>
    /// </summary>
    [Fact]
    public void Generate_ScopeMessages_ReadCfgClassName_NotTheGenerationTimeName()
    {
        var enable = EnableBlockOf(FreezeScriptGenerator.Generate(SampleParams()));

        // the control: the literal must still be the value the CFG sets
        Assert.Contains("className", enable, System.StringComparison.Ordinal);
        Assert.Contains("'BP_Teammate_C'", enable, System.StringComparison.Ordinal);

        foreach (var marker in new[]
                 { "armed: no live instances of", "CAP REACHED", "[Freeze] Started:" })
        {
            var lines = enable.Split('\n')
                              .Where(l => l.Contains(marker, System.StringComparison.Ordinal))
                              .ToList();
            Assert.True(lines.Count == 1,
                $"expected exactly one line carrying \"{marker}\", found {lines.Count}");
            Assert.Contains("CFG.className", lines[0], System.StringComparison.Ordinal);
            Assert.DoesNotContain("BP_Teammate_C", lines[0], System.StringComparison.Ordinal);
        }
    }

    private static string EnableBlockOf(string script)
    {
        var e = script.IndexOf("[ENABLE]", System.StringComparison.Ordinal);
        var d = script.IndexOf("[DISABLE]", System.StringComparison.Ordinal);
        return script.Substring(e, d - e);
    }

    private static FreezeScriptParams SampleParams() => new()
    {
        ClassName      = "BP_Teammate_C",
        PropertyName   = "CurrentHealth",
        PropertyOffset = 0x4F8,
        UeTypeName     = "FloatProperty",
        PropertySize   = 4,
        BoolFieldMask  = 0,
        BoolNative     = false,
        ValueLiteral   = "9999.0",
    };

    [Fact]
    public void Generate_ReadsStartOutcome_NotJustThePcallStatus()
    {
        var script = FreezeScriptGenerator.Generate(SampleParams());

        // Five captures: pcall status, then start()'s own (ok, err, count, capped).
        // `scapped` is in the tuple because of the derived scope — a capped pool makes the
        // count a floor rather than a total, and dropping the capture here would put
        // the caveat out of reach. (`[FREEZESCOPE-2026-08-18]`)
        Assert.Contains("local sok, sok2, serr, scount, scapped = pcall(handleOrErr.start)",
                        script);
    }

    [Fact]
    public void Generate_HardFailure_StopsTimersUnticksAndReturns()
    {
        var enable = EnableBlockOf(FreezeScriptGenerator.Generate(SampleParams()));

        // start() has already created both timers and no slot holds the handle, so leaving
        // without a stop strands them writing into the game with nothing able to reach them.
        var failIdx   = enable.IndexOf("elseif not sok2 then", System.StringComparison.Ordinal);
        var stopIdx   = enable.IndexOf("pcall(handleOrErr.stop)", failIdx, System.StringComparison.Ordinal);
        var returnIdx = enable.IndexOf("return", failIdx, System.StringComparison.Ordinal);
        Assert.True(stopIdx > failIdx && stopIdx < returnIdx, "hard-failure branch must stop the timers");
        // ⚠ Not the literal `if memrec then memrec.Active = false end`: that is the BROKEN shape.
        // CE ignores an in-[ENABLE] untick entirely, because setActive exits early while fActive is
        // still false and then sets it true after the script returns ([FREEZEUNTICK-2026-08-20]),
        // so an assertion on it passes while the untick does nothing. What the branch has to do is
        // untick DEFERRABLY, via the shared emitter.
        Assert.Contains(CeLuaHygiene.DeferredUntickLua().Trim(), enable, System.StringComparison.Ordinal);
    }

    [Fact]
    public void Generate_HardFailurePath_ReturnsBeforeTheWindowClose()
    {
        // CLAUDE.md: "On ANY error path the close MUST be unreachable." A reorder
        // that moved the close above the bail-out would still compile and still
        // pass every "contains" assertion — this is the one that catches it.
        var enable = EnableBlockOf(FreezeScriptGenerator.Generate(SampleParams()));

        var bailIdx  = enable.IndexOf("'[Freeze] nothing was frozen:", System.StringComparison.Ordinal);
        var closeIdx = enable.IndexOf(CeLuaHygiene.CloseCall, System.StringComparison.Ordinal);
        Assert.True(bailIdx >= 0, "the hard-failure message must be emitted");
        Assert.True(closeIdx >= 0, "the success close must still be emitted");
        Assert.True(bailIdx < closeIdx,
            "the hard-failure bail-out must precede the close, or the window shuts over an error");

        // And the return that makes it unreachable sits between the two.
        var returnIdx = enable.IndexOf("return", bailIdx, System.StringComparison.Ordinal);
        Assert.True(returnIdx > bailIdx && returnIdx < closeIdx,
            "the bail-out must return before reaching the close");
    }

    [Fact]
    public void Generate_ArmedButEmpty_DoesNotUntick_AndKeepsTheWindowOpen()
    {
        // A class-wide freeze armed before its instances spawn is the helper's
        // advertised purpose, so zero live instances must NOT untick the record —
        // that would turn the feature into the bug. It must still be visible, and
        // the window must stay up to show it.
        var enable = EnableBlockOf(FreezeScriptGenerator.Generate(SampleParams()));

        Assert.Contains("elseif scount == 0 then", enable);
        // ⚠ The anchor deliberately does NOT include the class name. `... no live instances of
        // BP_Teammate_C` would PIN the generation-time literal — the `[FREEZECFGNAME-2026-08-22]`
        // hazard: edit `className` in the CFG (which the script itself tells you to do) and every
        // message goes on naming the class you replaced. The name is incidental to what this test
        // is about — that the armed branch exists and does not untick — and using it as a
        // convenient anchor would make that hazard look intentional.
        Assert.Contains("[Freeze] armed: no live instances of", enable);

        // The close is gated on a reported outcome, a non-zero count, AND an
        // un-capped pool — a capped one printed a caveat that must not be closed over.
        Assert.Contains("if sok2 == true and scount ~= 0 and not scapped and DEBUG == 0 then",
                        enable);

        // The armed branch must not carry an untick. Slice from the branch to the
        // end of the if-chain and assert the untick is not inside it.
        var armedIdx = enable.IndexOf("elseif scount == 0 then", System.StringComparison.Ordinal);
        var endIdx   = enable.IndexOf("\nend", armedIdx, System.StringComparison.Ordinal);
        var armedBranch = enable.Substring(armedIdx, endIdx - armedIdx);
        Assert.DoesNotContain("memrec.Active = false", armedBranch);
    }

    [Fact]
    public void Generate_OlderHelper_IsReportedAsUnknown_NotAsSuccessOrFailure()
    {
        // A helper at <= 1.1 returns nothing from start(), so sok2 is nil. Calling
        // that a success (close the window, stay ticked) or a failure (untick a
        // freeze that may well be running) would both be invented verdicts.
        var enable = EnableBlockOf(FreezeScriptGenerator.Generate(SampleParams()));

        var nilIdx = enable.IndexOf("if sok2 == nil then", System.StringComparison.Ordinal);
        Assert.True(nilIdx >= 0, "the old-helper state must be handled first");

        var failIdx = enable.IndexOf("elseif not sok2 then", System.StringComparison.Ordinal);
        Assert.True(failIdx > nilIdx,
            "nil must be tested BEFORE `not sok2`, or an old helper is misread as a hard failure");

        Assert.Contains("older ue5_freeze_helper.lua", enable);
        // `sok2 == true` in the close condition is what keeps nil from closing.
        Assert.Contains("sok2 == true", enable);
    }

    [Fact]
    public void Generate_ClassNameWithQuote_IsEscaped()
    {
        var p = new FreezeScriptParams
        {
            ClassName      = "Weird'Class",
            PropertyName   = "X",
            PropertyOffset = 0x10,
            UeTypeName     = "IntProperty",
            PropertySize   = 4,
            BoolFieldMask  = 0,
            BoolNative     = false,
            ValueLiteral   = "1",
        };

        var script = FreezeScriptGenerator.Generate(p);

        // Single quote must be backslash-escaped inside the Lua literal
        Assert.Contains(@"className          = 'Weird\'Class',", script);
    }

    [Fact]
    public void Generate_OffsetRendersAsHex()
    {
        // 256 = 0x100 -- verify the formatter produces 0x{X} not 256.
        var p = new FreezeScriptParams
        {
            ClassName      = "Foo",
            PropertyName   = "Bar",
            PropertyOffset = 256,
            UeTypeName     = "IntProperty",
            PropertySize   = 4,
            BoolFieldMask  = 0,
            BoolNative     = false,
            ValueLiteral   = "0",
        };

        var script = FreezeScriptGenerator.Generate(p);

        Assert.Contains("propOffset         = 0x100,", script);
    }

    // ==================================================================
    // [FREEZESTUCK-2026-08-18] — an abandoned freeze must not leave the record ACTIVE.
    //
    // The helper stops writing after MAX_FAIL_STREAK failed rescans. If it says so only
    // with a print() into a Lua Engine window this generator has already closed, CE keeps
    // showing a ticked record (a red X on the checkbox means ACTIVE, not failed), so
    // the user is told a cheat is applied while nothing is being written — and advice
    // to "re-enable the record" is unfollowable, because nothing disabled it.
    //
    // The BEHAVIOUR is proven by scripts/tests/freeze_helper_test.lua, which runs the
    // helper against a stubbed CE (including a memory record whose Active=false
    // dispatches the [DISABLE] chunk, so the reentrancy hazard is real there). These
    // are the tripwires for the half that lives in the generated script.
    // ==================================================================

    [Fact]
    public void Generate_HandsTheCeRecordToTheHelper()
    {
        var enable = EnableBlockOf(FreezeScriptGenerator.Generate(SampleParams()));

        // Without this the helper has nothing to untick and the checkbox keeps lying.
        Assert.Contains("CFG.memrec = memrec", enable);

        // It must reach the helper BEFORE the handle is built, or the handle it is
        // stored in does not have it.
        var wireIdx  = enable.IndexOf("CFG.memrec = memrec", System.StringComparison.Ordinal);
        var buildIdx = enable.IndexOf("pcall(freezeProperty, CFG)", System.StringComparison.Ordinal);
        Assert.True(buildIdx > wireIdx,
            "the record must be in CFG before freezeProperty reads it");
    }

    [Fact]
    public void FreezeHelper_Abandonment_UnticksTheRecordAndSaysSo()
    {
        var lua = FreezeHelperLuaResource.Read();

        // The record travels into the handle...
        Assert.Contains("cfg.memrec", lua);
        // ...and the abandonment path drives it inactive.
        Assert.Contains("abandonAndUntick", lua);
        Assert.Contains("rec.Active = false", lua);

        // Deferred, not inline: setting Active=false runs [DISABLE], which calls
        // stop(), which destroys the timer whose handler is on the stack.
        Assert.Contains("timer.destroy()", lua);

        // ...and the diagnosis must not be killed by its own fix. Unticking runs
        // [DISABLE], whose last line is this generator's auto-close, so a print()
        // into the Lua Engine window disappears the moment the record clears.
        Assert.Contains("pcall(showMessage, message)", lua);

        // The unfollowable advice must be absent, not merely joined by better wording —
        // it tells the user to re-enable a record that was never disabled.
        Assert.DoesNotContain("Re-enable the record after fixing it.", lua);
        Assert.Contains("has been unticked", lua);
        // ...and the no-record case still tells the truth about who has to act.
        Assert.Contains("Untick and re-tick this record", lua);
    }

    // ==================================================================
    // [FREEZESCOPE-2026-08-18] — the freeze must not hold the DECLARING class only.
    //
    // A Property Search row for an inherited field is keyed to the class that
    // DECLARES it, so freezing a pawn's bCanBeDamaged submits "Actor", and an exact-name
    // pool returns one incidental debug actor. The Force submenu on the SAME ROW walks
    // subclasses (Solide), and the freeze must ask for the same derived scope.
    // ==================================================================

    [Fact]
    public void Generate_AsksForTheDerivedScope()
    {
        var script = FreezeScriptGenerator.Generate(SampleParams());

        // In the EDITABLE block, because narrowing the scope is a legitimate thing to
        // want and CFG is where this script documents its knobs.
        Assert.Contains("derived            = true,", script);
    }

    [Fact]
    public void FreezeHelper_DerivedScope_IsWiredAllTheWayToTheWire()
    {
        var lua = FreezeHelperLuaResource.Read();

        // The request flag reaches the mailbox...
        Assert.Contains("LI_IN_DERIVED", lua);
        Assert.Contains("writeInteger(mb + OFF_CMD_FLAGS", lua);

        // ...the reply is unpacked at the WIDER stride, which is the half that fails
        // silently: at 8 bytes the second "address" is entry 1's class pointer.
        Assert.Contains("ENTRY_SIZE_DERIVED", lua);

        // ...and each entry keeps its own identity witness, because a sweep across
        // subclasses has no single class for the contract-2 page witness to name.
        Assert.Contains("handle._cacheCls", lua);

        // Truncation is read from the DLL rather than guessed from the page size.
        Assert.Contains("LI_OUT_TRUNCATED", lua);
        Assert.Contains("handle.isTruncated", lua);
    }

    [Fact]
    public void Generate_CappedPool_IsReportedAsAFloorNotATotal()
    {
        var enable = EnableBlockOf(FreezeScriptGenerator.Generate(SampleParams()));

        Assert.Contains("elseif scapped then", enable);
        Assert.Contains("CAP REACHED", enable);
        Assert.Contains("floor, not a total", enable);

        // A capped pool is a SUCCESS, so it must not untick — same rule as the
        // armed-but-empty branch beside it.
        var idx = enable.IndexOf("elseif scapped then", System.StringComparison.Ordinal);
        var end = enable.IndexOf("\nend", idx, System.StringComparison.Ordinal);
        Assert.DoesNotContain("memrec.Active = false", enable.Substring(idx, end - idx));
    }

    [Fact]
    public void HeldClassName_PrefersTheDefiningClass()
    {
        // One definition, shared by the dialog's "Class:" row and the script the VM
        // builds — choosing separately, they could disagree.
        Assert.Equal("Actor", FreezeScriptGenerator.HeldClassName("BP_Pawn_C", "Actor"));
        Assert.Equal("BP_Pawn_C", FreezeScriptGenerator.HeldClassName("BP_Pawn_C", ""));
        Assert.Equal("BP_Pawn_C", FreezeScriptGenerator.HeldClassName("BP_Pawn_C", null));
        Assert.Equal("", FreezeScriptGenerator.HeldClassName(null, null));
    }

    // ── a MISSPELLED class must be indistinguishable from an empty one ─────────────────────
    //
    // The DLL answers SetDone(0) for both -- Mimic.cpp's HandleListInstances cannot tell a
    // class with no live instances from a name that matches nothing -- so neither can the
    // script. "Armed, 0 right now" is the honest report; naming a typo would be a GUESS, which
    // is exactly what CLAUDE.md's mailbox rule forbids ("Never report a mailbox failure by
    // guessing"). ue5_freeze_helper.lua `tick` states the rule at the implementation; these
    // tests enforce it, so "class not found -- check the spelling" cannot be added as an
    // improvement with every test staying green.
    //
    // ⚠ This is an ABSENCE check, so it proves its own CHANNEL first (working-lessons 2.10):
    // the armed line must BE there, or the vocabulary sweep below passes over a script that
    // simply has no scount == 0 branch at all.
    [Fact]
    public void AnEmptyOrMisspelledClass_IsReportedAsArmed_AndNeverAsATypo()
    {
        string script = FreezeScriptGenerator.Generate(new FreezeScriptParams
        {
            ClassName = "NoSuchClassXyzzy", PropertyName = "TickCount", PropertyOffset = 0x6A8,
            UeTypeName = "IntProperty", PropertySize = 4, BoolFieldMask = 0, BoolNative = false, ValueLiteral = "1",
        });

        // CHANNEL: the zero branch exists and says what it should.
        Assert.Contains("elseif scount == 0 then", script, StringComparison.Ordinal);
        Assert.Contains("[Freeze] armed: no live instances of", script, StringComparison.Ordinal);

        // ...and it says nothing about the NAME being wrong. Case-insensitive, because the
        // failure mode is someone writing a friendly sentence, not matching our casing.
        foreach (var claim in new[]
                 { "typo", "misspell", "spelling", "spelled", "no such class",
                   "class not found", "does not exist", "check the class name", "unknown class" })
            Assert.False(script.Contains(claim, StringComparison.OrdinalIgnoreCase),
                $"the freeze script claims \"{claim}\" — but the DLL returns SetDone(0) for BOTH a "
                + "misspelled class and a live-but-empty one, so that is a guess, not a diagnosis. "
                + "See ue5_freeze_helper.lua's note at the SetDone(0) handling.");

        // The same zero is ALSO the armed-and-waiting case, so it must neither close the window
        // over the notice nor untick a freeze that is legitimately running.
        Assert.Contains("sok2 == true and scount ~= 0 and not scapped", script, StringComparison.Ordinal);
    }

    // ---- the checked-in fixture the lua rig runs -------------------------------------
    //
    // scripts/tests/freeze_enable_capped_test.lua LOADS and EXECUTES a real emitted
    // [ENABLE] block, because a text assertion structurally cannot tell a reachable
    // branch from dead code. For example, replacing `elseif scapped then`
    // with `elseif false then` leaves the string "CAP REACHED" in the script -- so the
    // Assert.Contains below still PASSES -- while the rig catches it, because it runs.
    //
    // The fixture is CHECKED IN rather than captured by hand into out/, which is
    // gitignored scratch: contract_check_test.lua and the two slotsym rigs depend on
    // manual captures there and are simply unrunnable on a clean checkout. This test is
    // what stops the checked-in copy going stale.

    internal static FreezeScriptParams FreezeFixtureParams() => new()
    {
        ClassName = "DumperTestActor", PropertyName = "TickCount", PropertyOffset = 0x6A8,
        UeTypeName = "IntProperty", PropertySize = 4, BoolFieldMask = 0, BoolNative = false, ValueLiteral = "9999",
    };

    private static string FindRepoDir()
    {
        // The marker is build.ps1, which exists at the repository root and nowhere else. Not
        // CLAUDE.md: a folder's own rules live in a CLAUDE.md beside it (ui/CLAUDE.md), so a walk
        // up from the test output would stop at ui/ and look for the fixture under ui\scripts.
        var d = new System.IO.DirectoryInfo(System.AppContext.BaseDirectory);
        while (d != null && !System.IO.File.Exists(System.IO.Path.Combine(d.FullName, "build.ps1")))
            d = d.Parent;
        Assert.NotNull(d);
        return d!.FullName;
    }

    // [FIXED-ARRAY-REST-2026-12-23] An array's first value is `Stats[0]` in a row and was `Stats` in the records people
    // saved: one field, so one slot, or two ticked records write it in turn.
    [Theory]
    [InlineData("Stats[0]", "Stats@0x40")]
    [InlineData("Stats", "Stats@0x40")]
    [InlineData("Stats[2]", "Stats[2]@0x40")]
    public void Generate_AnArraysFirstValue_SharesTheSlotOfItsPlainName(string name, string slot)
    {
        var script = FreezeScriptGenerator.Generate(new FreezeScriptParams
        {
            ClassName = "Gun", PropertyName = name, PropertyOffset = 0x40, UeTypeName = "IntProperty", PropertySize = 4,
            BoolFieldMask = 0, BoolNative = false, ValueLiteral = "5",
        });

        Assert.Contains($"(tostring(CFG.className) .. '::{slot}')", script);
        Assert.Contains($"-- Property Freeze: Gun::{name}\n", script);
    }

    [Fact]
    public void TheCheckedInFixture_IsStillWhatTheGeneratorEmits()
    {
        string path = System.IO.Path.Combine(
            FindRepoDir(), "scripts", "tests", "fixtures", "freeze_enable.lua.txt");
        Assert.True(System.IO.File.Exists(path), "fixture missing: " + path);

        string fresh  = Norm(FreezeScriptGenerator.Generate(FreezeFixtureParams()));
        if (System.Environment.GetEnvironmentVariable("UE5_WRITE_FIXTURE") == "1") System.IO.File.WriteAllText(path, fresh);
        string onDisk = Norm(System.IO.File.ReadAllText(path));

        Assert.True(onDisk == fresh,
            "scripts/tests/fixtures/freeze_enable.lua.txt no longer matches what "
            + "FreezeScriptGenerator emits, so freeze_enable_capped_test.lua is running an OLD "
            + "script and its result means nothing about the current generator. Regenerate it "
            + "(UE5_WRITE_FIXTURE=1 in the environment of this test) and re-run that rig.");

        // Line endings only -- the rig normalises the same way when it reads the file, so a
        // CRLF/LF difference must not fail this and a CONTENT difference must.
        static string Norm(string s) => s.Replace(((char)13).ToString(), string.Empty);
    }

    [Fact]
    public void FreezeHelperLuaResource_Read_ReturnsNonTrivialContent()
    {
        var content = FreezeHelperLuaResource.Read();

        Assert.NotNull(content);
        Assert.True(content.Length > 500,
            $"freeze helper content suspiciously short ({content.Length} chars)");
        // Sanity check: contains the public API surface the generator depends on.
        Assert.Contains("freezeProperty", content);
        Assert.Contains("CMD_LIST_INSTANCES", content);
    }
}
