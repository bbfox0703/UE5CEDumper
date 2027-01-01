using System;
using System.Collections.Generic;
using System.Linq;
using System.Text;
using UE5DumpUI.Models;
using UE5DumpUI.Services;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// Locks the shared CE-Lua "hygiene" convention that every generated AA Script
/// follows:
/// <list type="bullet">
///   <item>a DEBUG preamble (<c>local DEBUG = UE5_DEBUG or 0</c> + <c>dbg</c>);</item>
///   <item>diagnostics go through <c>dbg()</c> (quiet unless the flag is set);</item>
///   <item>on a clean, DEBUG-off finish the Lua Engine window auto-closes;</item>
///   <item>error paths keep <c>showMessage()</c> and do NOT auto-close.</item>
/// </list>
/// If any generator drifts from this, the whole "don't cover Cheat Engine with
/// the Lua Engine window" UX regresses -- these tests are the guardrail.
/// </summary>
public class CeLuaHygieneTests
{
    // ==================================================================
    // The shared emitter
    // ==================================================================

    [Fact]
    public void Preamble_emits_global_master_with_per_script_override()
    {
        var sb = new StringBuilder();
        CeLuaHygiene.AppendDebugPreamble(sb);
        var s = sb.ToString();

        Assert.Contains("local DEBUG = UE5_DEBUG or 0", s);
        Assert.Contains("local function dbg(...) if DEBUG ~= 0 then print(...) end end", s);
        Assert.DoesNotContain("\r", s);   // LF-only for CE
    }

    [Fact]
    public void CloseOnSuccess_without_condition_gates_only_on_debug()
    {
        var sb = new StringBuilder();
        CeLuaHygiene.AppendCloseOnSuccess(sb);
        Assert.Equal(
            "if DEBUG == 0 then synchronize(function() getLuaEngine().Close() end) end\n",
            sb.ToString());
    }

    [Fact]
    public void CloseOnSuccess_with_condition_ands_it_before_debug()
    {
        var sb = new StringBuilder();
        CeLuaHygiene.AppendCloseOnSuccess(sb, "not hadError");
        Assert.Equal(
            "if not hadError and DEBUG == 0 then synchronize(function() getLuaEngine().Close() end) end\n",
            sb.ToString());
    }

    [Fact]
    public void CloseCall_is_the_canonical_close_expression()
    {
        Assert.Equal("synchronize(function() getLuaEngine().Close() end)", CeLuaHygiene.CloseCall);
    }

    /// <summary>
    /// The idle wait measures a real deadline, as the status wait does. Counting
    /// <c>sleep(1)</c> iterations against a millisecond constant would make a "100 ms"
    /// constant really ~1.55 s — an error in the LONG direction, which breaks nothing
    /// visible and so goes unnoticed. Both halves are pinned here: a real clock, and a
    /// constant that states the duration it actually produces.
    /// </summary>
    [Fact]
    public void IdleWait_measures_a_real_deadline_not_sleep_iterations()
    {
        var sb = new StringBuilder();
        CeLuaHygiene.AppendIdleWait(sb, "mb", "return nil, 'busy'");
        var s = sb.ToString();

        Assert.Contains("getTickCount", s);
        Assert.Contains($"_idleT0 >= {CeMailboxLayout.MailboxIdleWaitMs}", s);
        Assert.Contains($"_idleIters >= {CeMailboxLayout.MailboxIdleWaitIters}", s);
        Assert.DoesNotContain("idleWaited", s);
        Assert.DoesNotContain("\r", s);

        // The fallback count stands in for the deadline, so the two must agree. At the
        // 15.47 ms a sleep(1) costs they are within one tick of each other; an edit to
        // one alone would silently open a gap between them.
        double fallbackMs = CeMailboxLayout.MailboxIdleWaitIters * 15.47;
        Assert.InRange(fallbackMs, CeMailboxLayout.MailboxIdleWaitMs * 0.9,
                                   CeMailboxLayout.MailboxIdleWaitMs * 1.1);
    }

    // [A1-LUA-WAIT] EXACTLY one deadline governs. `tick and (elapsed >= Ms) or (iters >= N)` evaluates the iteration arm
    // whenever the elapsed test is FALSE (Lua's `a and b or c` takes c when b is false), so a wait in that form runs to
    // min(real ms, N x sleep cost) -- up to ~15x short where sleep(1) is cheap. There is no Lua runtime in this suite, so
    // the pin is on the helpers' own SHAPE: the iteration count lives only in the `else` of the getTickCount branch.
    [Fact]
    public void Both_waits_have_one_deadline_the_iteration_count_only_without_getTickCount()
    {
        var idle = new StringBuilder();
        CeLuaHygiene.AppendIdleWait(idle, "mb", "return nil, 'busy'");
        var wait = new StringBuilder();
        CeLuaHygiene.AppendMailboxWait(wait, "Tag", MailboxTimeout.ReturnReason);

        foreach (var (name, s, tick, iters) in new[]
                 {
                     ("idle", idle.ToString(), "_idleTick", "_idleIters"),
                     ("wait", wait.ToString(), "_tick", "_iters"),
                 })
        {
            Assert.DoesNotMatch(tick + @" and \([^\n]*\) or \(" + iters + " >=", s);   // the `a and b or c` form
            var lines = s.Split('\n');
            int ifTick = -1;
            for (int i = 0; i < lines.Length; i++)
                if (System.Text.RegularExpressions.Regex.IsMatch(lines[i].Trim(), @"^(?:if|elseif) " + tick + " then "))
                { ifTick = i; break; }
            Assert.True(ifTick >= 0, $"{name}: no getTickCount branch");
            string next = ifTick + 1 < lines.Length ? lines[ifTick + 1].Trim() : "";
            Assert.True(next.StartsWith("else ", StringComparison.Ordinal) && next.Contains(iters + " >=", StringComparison.Ordinal),
                $"{name}: the iteration fallback must be the `else` of the getTickCount branch, found \"{next}\"");
        }
    }

    // [A1-SLOTSYM-FAILED] CE runs [DISABLE] on the deferred untick after EVERY failed ENABLE, and every ENABLE bail returns
    // BEFORE the register step -- so a bare refcount would let a failed second "Get GWorld" record drop a LIVE record's
    // symbol (A still ticked, UE_GWorld gone). Ownership is per RECORD: the
    // release decrements only for a record that registered; the count stays the fallback when there is no memrec.
    [Fact]
    public void SlotSymbol_release_only_releases_what_this_record_registered()
    {
        var reg = new StringBuilder();
        CeLuaHygiene.AppendSlotSymbolRegister(reg, "UE_GWorld", "addr");
        var rel = new StringBuilder();
        CeLuaHygiene.AppendSlotSymbolRelease(rel, "UE_GWorld", "GWorld");
        string r = reg.ToString(), d = rel.ToString();

        Assert.Contains("UE5_slotSymHolders['UE_GWorld'][memrec.ID] = true", r);   // a successful register is recorded
        int own = d.IndexOf("_hs[memrec.ID]", StringComparison.Ordinal);
        int dec = d.IndexOf("local _rc =", StringComparison.Ordinal);
        Assert.True(own >= 0 && dec > own, "the release must check this record's ownership BEFORE it decrements");
        Assert.Contains("never registered by this record", d);
    }

    // The order above stays right under an ownership test that is always true. What the blocks DO is
    // scripts/tests/slot_symbol_owner_test.lua's, which runs this file: a change here means writing it anew
    // (UE5_WRITE_FIXTURE=1) and running that rig.
    [Fact]
    public void TheSlotSymbolFixture_IsWhatTheEmittersEmit()
    {
        var sb = new StringBuilder();
        CeLuaHygiene.AppendSlotSymbolRegister(sb, "UE_GWorld", "addr");
        sb.Append("-- [DISABLE]\n");
        CeLuaHygiene.AppendSlotSymbolRelease(sb, "UE_GWorld", "GWorld");
        string fresh = sb.ToString().Replace("\r", "");

        var d = new System.IO.DirectoryInfo(System.AppContext.BaseDirectory);
        while (d != null && !System.IO.File.Exists(System.IO.Path.Combine(d.FullName, "build.ps1"))) d = d.Parent;
        string path = System.IO.Path.Combine(d!.FullName, "scripts", "tests", "fixtures", "slot_symbol.lua.txt");
        if (System.Environment.GetEnvironmentVariable("UE5_WRITE_FIXTURE") == "1") System.IO.File.WriteAllText(path, fresh);
        Assert.Equal(fresh, System.IO.File.ReadAllText(path).Replace("\r", ""));
    }

    /// <summary>The idle wait and the status wait land in the SAME Lua scope in three
    /// generators (Teleport, CoordLibrary, PointerQuery), so their locals must not
    /// collide — the second declaration would shadow the first's deadline.</summary>
    [Fact]
    public void IdleWait_and_MailboxWait_locals_do_not_collide()
    {
        var idle = new StringBuilder();
        CeLuaHygiene.AppendIdleWait(idle, "mb", "return nil, 'busy'");
        var wait = new StringBuilder();
        CeLuaHygiene.AppendMailboxWait(wait, "Tag", MailboxTimeout.ReturnReason);

        foreach (var name in new[] { "_tick", "_t0", "_iters", "_st", "_over", "_msg" })
            Assert.DoesNotContain($"local {name}", idle.ToString());
        foreach (var name in new[] { "_idleTick", "_idleT0", "_idleIters", "_idleOver" })
            Assert.DoesNotContain($"local {name}", wait.ToString());
    }

    // ==================================================================
    // The wait loops, checked STRUCTURALLY
    // ==================================================================
    //
    // An AppendMailboxWait whose `sleep(1); _pump(); _iters = _iters + 1` sits above the
    // `while`, and above the `local _t0, _iters` it increments, breaks two ways at once:
    //
    //   * `_iters` binds to a nil GLOBAL, so `_iters + 1` raises on the FIRST execution —
    //     after the command is already written to the mailbox, so the DLL runs it and
    //     every statement after the wait (result read, state<0 diagnosis, untick,
    //     auto-close) is skipped, in the generators that call this.
    //   * the loop body is left with no sleep and no pump at all: a 100% CPU spin that
    //     freezes Cheat Engine for the whole deadline.
    //
    // A check like `Assert.Contains("_pump()", …)` cannot see either: a substring is true
    // no matter WHERE the line lands. These two read position instead: one says nothing
    // may be used before it is declared, the other says the sleep and the pump belong to
    // the loop BODY. Together they reject both halves.

    public static IEnumerable<object[]> WaitEmitters() => new List<object[]>
    {
        new object[] { "idle",   "_idlePump" },
        new object[] { "untick", "_pump" },
        new object[] { "flag",   "_pump" },
        new object[] { "reason", "_pump" },
        new object[] { "raise",  "_pump" },
        new object[] { "silent", "_pump" },
    };

    /// <summary>
    /// Lua has no declaration hoisting: a name read above its <c>local</c> is a different
    /// variable — the global — and globals are nil until assigned. Arithmetic on one raises.
    /// </summary>
    [Theory]
    [MemberData(nameof(WaitEmitters))]
    public void Wait_loops_never_use_a_local_before_its_declaration(string key, string _)
    {
        var lines = CodeLines(WaitText(key));

        foreach (var name in lines.SelectMany(DeclaredOn).Distinct())
        {
            int declared = Array.FindIndex(lines, l => DeclaredOn(l).Contains(name));
            int used     = Array.FindIndex(lines, l => UsesIdentifier(l, name));

            Assert.True(used >= declared,
                $"{key}: '{name}' is read on line {used + 1} but only declared on line " +
                $"{declared + 1}. In Lua that read hits the nil GLOBAL of the same name, so " +
                $"`{name} = {name} + 1` raises immediately.\n\n{Numbered(lines)}");
        }
    }

    /// <summary>
    /// The sleep and the pump must be the loop's own statements. Above the loop they run
    /// once and leave a spin; nested deeper (inside the timeout <c>if</c>, say) they run
    /// only on the branch that is already giving up, which is the same spin on the path
    /// that matters.
    /// </summary>
    [Theory]
    [MemberData(nameof(WaitEmitters))]
    public void Wait_loops_sleep_and_pump_inside_the_loop_body(string key, string pump)
    {
        var lines = CodeLines(WaitText(key));

        int whileAt = Array.FindIndex(lines,
            l => l.TrimStart().StartsWith("while ", StringComparison.Ordinal));
        int endAt = Array.FindLastIndex(lines, l => l.Trim() == "end");
        Assert.True(whileAt >= 0 && endAt > whileAt,
            $"{key}: no `while … do` … `end` to check.\n\n{Numbered(lines)}");

        var sleeps = Enumerable.Range(0, lines.Length)
            .Where(i => lines[i].Contains("sleep(", StringComparison.Ordinal))
            .ToArray();

        // A wait loop with no sleep is a busy-spin, whatever else it gets right.
        Assert.True(sleeps.Length > 0,
            $"{key}: the wait loop never sleeps — it will burn a core until its deadline." +
            $"\n\n{Numbered(lines)}");

        foreach (int i in sleeps)
        {
            Assert.True(i > whileAt && i < endAt,
                $"{key}: the sleep on line {i + 1} is OUTSIDE the loop (`while` on line " +
                $"{whileAt + 1}, `end` on line {endAt + 1}), so the body spins.\n\n{Numbered(lines)}");

            // The emitters are called here with indent "", so the body's own level is
            // exactly two spaces. Deeper means it sits inside a nested block.
            Assert.True(Indent(lines[i]) == "  ",
                $"{key}: the sleep on line {i + 1} is indented \"{Indent(lines[i])}\", not the " +
                $"loop body's \"  \" — it is nested inside a branch.\n\n{Numbered(lines)}");

            Assert.True(UsesIdentifier(lines[i], pump),
                $"{key}: the sleep on line {i + 1} does not call {pump}(). CE's Lua sleep is a " +
                $"bare Win32 Sleep and pumps nothing, so the wait freezes Cheat Engine." +
                $"\n\n{Numbered(lines)}");
        }
    }

    private static string WaitText(string key)
    {
        var sb = new StringBuilder();
        switch (key)
        {
            case "idle":   CeLuaHygiene.AppendIdleWait(sb, "mb", "return nil, 'busy'"); break;
            case "untick": CeLuaHygiene.AppendMailboxWait(sb, "Tag", MailboxTimeout.UntickAndReturn); break;
            case "flag":   CeLuaHygiene.AppendMailboxWait(sb, "Tag", MailboxTimeout.FlagAndBreak); break;
            case "reason": CeLuaHygiene.AppendMailboxWait(sb, "Tag", MailboxTimeout.ReturnReason); break;
            case "raise":  CeLuaHygiene.AppendMailboxWait(sb, "Tag", MailboxTimeout.RaiseError); break;
            default:       CeLuaHygiene.AppendMailboxWait(sb, "Tag", MailboxTimeout.SilentReturn); break;
        }
        return sb.ToString();
    }

    /// <summary>
    /// Statement lines only. A whole-line <c>--</c> is dropped; a trailing one is NOT
    /// looked for, because stripping from the first <c>--</c> anywhere would also eat code
    /// after a <c>--</c> that happens to sit inside a Lua string. Neither wait emitter
    /// produces trailing comments, so the narrow rule is the safe one.
    /// </summary>
    private static string[] CodeLines(string lua) =>
        lua.Replace("\r", "").Split('\n')
           .Where(l => l.Trim().Length > 0
                       && !l.TrimStart().StartsWith("--", StringComparison.Ordinal))
           .ToArray();

    /// <summary>Names bound by a <c>local a, b = …</c> on this line; empty if it is not one.</summary>
    private static List<string> DeclaredOn(string line)
    {
        var names = new List<string>();
        var t = line.TrimStart();
        if (!t.StartsWith("local ", StringComparison.Ordinal)) return names;

        var decl = t.Substring("local ".Length);
        // The first '=' is always the assignment: no Lua `local` line can carry '==' ahead
        // of it, since there is nothing to compare yet.
        int eq = decl.IndexOf('=');
        if (eq >= 0) decl = decl.Substring(0, eq);

        foreach (var raw in decl.Split(','))
        {
            var n = raw.Trim();
            // Skips `local function …` and anything else that is not a bare binding.
            if (n.Length > 0 && IsIdentifier(n)) names.Add(n);
        }
        return names;
    }

    /// <summary>Whole-token match, so <c>_t0</c> does not hit inside <c>_t0x</c>.</summary>
    private static bool UsesIdentifier(string line, string name)
    {
        int i = 0;
        while ((i = line.IndexOf(name, i, StringComparison.Ordinal)) >= 0)
        {
            int after = i + name.Length;
            bool left  = i == 0 || !IsIdentChar(line[i - 1]);
            bool right = after >= line.Length || !IsIdentChar(line[after]);
            if (left && right) return true;
            i = after;
        }
        return false;
    }

    private static bool IsIdentChar(char c) => c == '_' || char.IsLetterOrDigit(c);

    private static bool IsIdentifier(string s)
    {
        if (s.Length == 0 || char.IsDigit(s[0])) return false;
        foreach (var c in s) if (!IsIdentChar(c)) return false;
        return true;
    }

    private static string Indent(string line) =>
        line.Substring(0, line.Length - line.TrimStart(' ').Length);

    /// <summary>The emitted Lua, numbered, so a failure shows WHERE rather than just what.</summary>
    private static string Numbered(string[] lines) =>
        string.Join("\n", lines.Select((l, i) => $"{i + 1,3}: {l}"));

    /// <summary>
    /// There is ONE Lua escape table, so no copy can be silently weaker: one handling
    /// backslash / quote / newline only would let CR, TAB and — the one that matters — a
    /// closing long bracket through verbatim. AOBMaker wraps
    /// the WHOLE script in <c>[==[ … ]==]</c>, so that byte sequence must not appear
    /// anywhere in the emitted text. The public names remain as forwarders; this pins
    /// that they really do forward.
    /// </summary>
    [Theory]
    [InlineData(@"plain")]
    [InlineData(@"it's")]
    [InlineData("line\nbreak")]
    [InlineData("carriage\rreturn")]
    [InlineData("tab\there")]
    [InlineData(@"back\slash")]
    [InlineData("close]]bracket")]
    [InlineData("close]==]bracket")]
    [InlineData("中文 with 標點，")]
    public void All_lua_escapers_agree_with_the_shared_one(string input)
    {
        var canonical = CeLuaHygiene.EscapeLuaString(input);
        Assert.Equal(canonical, BakedScriptGenerator.EscapeLua(input));
        Assert.Equal(canonical, FreezeScriptGenerator.EscapeLua(input));
    }

    /// <summary>The property that made the divergence dangerous: no escaped output may
    /// contain a closing long bracket of any level.</summary>
    [Theory]
    [InlineData("]]")]
    [InlineData("]=]")]
    [InlineData("]==]")]
    [InlineData("a]]b]==]c")]
    public void Escaped_output_never_contains_a_closing_long_bracket(string input)
    {
        var s = CeLuaHygiene.EscapeLuaString(input);
        Assert.DoesNotContain("]]", s, StringComparison.Ordinal);
        Assert.DoesNotContain("]=]", s, StringComparison.Ordinal);
        Assert.DoesNotContain("]==]", s, StringComparison.Ordinal);
    }

    // ==================================================================
    // Every self-contained generator carries the convention
    // ==================================================================

    /// <summary>The ungated prints of a stateful toggle: an untick the DLL did not take, over a busy mailbox and after a
    /// timeout [DISABLE-OFF-LOST-UNSAID], and the generator's own warnings. Each is a genuine problem, each is said once,
    /// and all belong to [DISABLE].</summary>
    private static void OnlyTheLostOffIsPrinted(string s, string tag, params string[] own)
    {
        var allowed = own.Append(" the DLL mailbox is busy with another command -- this OFF did not go through")
                         .Append(" this OFF did not go through").ToList();
        int disableAt = s.IndexOf("[DISABLE]", System.StringComparison.Ordinal);
        string start = $"print('[{tag}]";
        for (int p = s.IndexOf(start, System.StringComparison.Ordinal); p >= 0;
             p = s.IndexOf(start, p + 1, System.StringComparison.Ordinal))
        {
            string text = s[(p + start.Length)..];
            Assert.True(allowed.RemoveAll(a => text.StartsWith(a, System.StringComparison.Ordinal)) == 1,
                        "an ungated print that is not one of the allowed warnings: " + text[..60]);
            Assert.True(p > disableAt, "the warnings belong to [DISABLE]");
        }
        Assert.Empty(allowed);
    }

    [Fact]
    public void GodMode_gates_state_print_and_closes_on_success()
    {
        var s = ProtectionScriptGenerator.Generate();

        Assert.Contains("local DEBUG = UE5_DEBUG or 0", s);
        Assert.Contains("dbg('[GodMode]", s);                    // diagnostic gated
        OnlyTheLostOffIsPrinted(s, "GodMode");                  // no bare diagnostic print
        Assert.Contains(CeLuaHygiene.CloseCall, s);             // closes on success
        Assert.Contains("elseif DEBUG == 0 then", s);           // ...only when not an error
        Assert.Contains("showMessage('[GodMode]", s);           // errors still surface
    }

    [Fact]
    public void DebugCamera_gates_state_print_and_closes_on_success()
    {
        var s = DebugCameraScriptGenerator.Generate();

        Assert.Contains("local DEBUG = UE5_DEBUG or 0", s);
        Assert.Contains("dbg('[DebugCamera]", s);
        // [DEBUGCAM-QUEUED-OFF-NOESCALATE] Ungated prints are allowed only for warnings that flag a genuine problem
        // (CLAUDE.md's rule), both in [DISABLE]: a queued OFF leaves the camera on, and [DBGCAM-OFF-OVER-QUEUED-ON] an OFF
        // not sent over a queued ON leaves it to turn on. No other ungated [DebugCamera] print but the ones every toggle has.
        OnlyTheLostOffIsPrinted(s, "DebugCamera", " OFF did not complete", " OFF not sent");
        Assert.Contains(CeLuaHygiene.CloseCall, s);
        Assert.Contains("elseif DEBUG == 0 then", s);
        Assert.Contains("showMessage('[DebugCamera]", s);
    }

    [Theory]
    [InlineData(MovementScriptGenerator.Knob.WalkSpeed)]
    [InlineData(MovementScriptGenerator.Knob.Gravity)]
    [InlineData(MovementScriptGenerator.Knob.Jump)]
    public void Movement_knob_gates_state_print_and_closes_on_success(
        MovementScriptGenerator.Knob knob)
    {
        var s = MovementScriptGenerator.Generate(knob, 150.0);

        Assert.Contains("local DEBUG = UE5_DEBUG or 0", s);
        Assert.Contains("dbg('[Movement]", s);
        OnlyTheLostOffIsPrinted(s, "Movement");
        Assert.Contains(CeLuaHygiene.CloseCall, s);
        // [DISABLE] also closes on a clean untick.
        Assert.Contains("if DEBUG == 0 then synchronize(function() getLuaEngine().Close() end) end", s);
        // ...but a [DISABLE] mailbox timeout must RETURN (error path), never fall
        // through 'break' into the success-close. Both blocks use 'return'.
        Assert.DoesNotContain("then break end", s);
        Assert.DoesNotContain("\r", s);
    }

    /// <summary>
    /// The "a timeout is an error" rule, checked over EVERY generator instead of
    /// Movement alone. A bare <c>if elapsed >= … then break end</c> that falls straight
    /// into the auto-close shuts the Lua Engine window on the single outcome the user
    /// needs to read.
    ///
    /// <para>The assertion is deliberately about the EMITTED TEXT, not about intent: a
    /// bare <c>break</c> out of a mailbox wait is the exact shape CLAUDE.md forbids, and
    /// it is greppable. Note a bare <c>return</c> is not the fix everywhere — in a
    /// momentary [ENABLE] it would strand the record ticked — so the rule is "do not
    /// break silently", satisfied by setting <c>hadError</c> first.</para>
    /// </summary>
    [Theory]
    [MemberData(nameof(EveryGeneratedScript))]
    public void No_generator_breaks_a_mailbox_wait_silently(string name, string script)
    {
        // Only a script that waits has a wait to break: CE Find's walk up the record tree ends with a plain break.
        bool waits = script.Contains("sleep(", StringComparison.Ordinal)
                     || script.Contains("getTickCount", StringComparison.Ordinal);
        Assert.False(waits && script.Contains("then break end", StringComparison.Ordinal),
            $"{name}: a mailbox wait ends with a bare 'then break end'. A timeout is an " +
            "error — set hadError (and say so) before breaking, or the auto-close hides it.");

        // Anything that CAN close on success must gate that close on hadError, since the
        // only reason to track hadError is to make the close unreachable on failure.
        if (script.Contains("hadError", StringComparison.Ordinal))
        {
            Assert.True(
                script.Contains("not hadError", StringComparison.Ordinal),
                $"{name}: declares hadError but never gates anything on it.");
        }
    }

    public static TheoryData<string, string> EveryGeneratedScript()
    {
        var data = new TheoryData<string, string>();
        foreach (TeleportScriptGenerator.Action a in Enum.GetValues<TeleportScriptGenerator.Action>())
            data.Add($"Teleport.{a}", TeleportScriptGenerator.Generate(a));
        foreach (var k in Enum.GetValues<MovementScriptGenerator.Knob>())
            data.Add($"Movement.{k}", MovementScriptGenerator.Generate(k, 150.0));
        data.Add("Movement.GravityDirection", MovementScriptGenerator.GenerateGravityDirection(0, 0, -1));
        foreach (var t in Enum.GetValues<TimeDilationScriptGenerator.Target>())
            data.Add($"TimeDilation.{t}", TimeDilationScriptGenerator.Generate(t, 0.5));
        foreach (var f in Enum.GetValues<FlyScriptGenerator.FlyToggle>())
            data.Add($"Fly.{f}", FlyScriptGenerator.Generate(f));
        data.Add("Protection", ProtectionScriptGenerator.Generate());
        data.Add("SeeThrough", SeeThroughScriptGenerator.Generate());
        data.Add("Foreground", ForegroundScriptGenerator.Generate());
        data.Add("DebugCamera", DebugCameraScriptGenerator.Generate());
        data.Add("Dissect", DissectScriptGenerator.Generate());
        data.Add("AdjustedSymbol", AdjustedSymbolScriptGenerator.Generate(
            "gobjects_addr", "Game.exe", "48 8B 05 ?? ?? ?? ??", 3, 7, -0x10));
        data.Add("CeAutorun", CeAutorunScriptGenerator.Generate(@"D:\UE5Dumper.dll"));
        data.Add("CeFind", CeFindScriptGenerator.Build());
        data.Add("CeInject", CeInjectScriptGenerator.Generate(@"D:\UE5Dumper.dll"));
        data.Add("CeInject.Reminder", CeInjectScriptGenerator.GenerateReminder());
        data.Add("CoordLibrary", CoordLibraryScriptGenerator.Generate(
            [new CoordEntry { Label = "Gate", X = 1, Y = 2, Z = 3 }], out _));
        foreach (var t in Enum.GetValues<PointerQueryScriptGenerator.Target>())
            data.Add($"PointerQuery.{t}", PointerQueryScriptGenerator.Generate(t));
        data.Add("Freeze", FreezeScriptGenerator.Generate(new FreezeScriptParams
        {
            ClassName = "Hero", PropertyName = "Gold", PropertyOffset = 0x40,
            UeTypeName = "IntProperty", PropertySize = 4, BoolFieldMask = 0, BoolNative = false, ValueLiteral = "9999",
        }));
        var amount = new FunctionParamModel { Name = "Amount", TypeName = "IntProperty", Size = 4, Offset = 0 };
        data.Add("Invoke.NoArgs", InvokeScriptGenerator.Generate("Hero", "Heal", new FunctionInfoModel { Name = "Heal" }));
        data.Add("Invoke.Args", InvokeScriptGenerator.Generate("Hero", "GiveGold",
            new FunctionInfoModel { Name = "GiveGold", ParmsSize = 4, NumParms = 1, Params = [amount] }));
        data.Add("Baked", BakedScriptGenerator.Generate("Hero", "Heal", 24, new List<BakedParamValue>()));
        data.Add("Baked.Verify", BakedScriptGenerator.Generate("Hero", "Heal", 24, new List<BakedParamValue>(),
            returnParam: new BakedParamValue("ReturnValue", "IntProperty", 4, 16, "0"), verifyReturn: true));
        foreach (var e in StandaloneTrainerScriptGenerator.Generate(new TrainerOffsets
                 {
                     Code = 1, Chain = new List<TrainerChainHop>(),
                     PawnToRoot = 0x150, RootToRelLoc = 0x128, FVectorWidth = 12,
                     PawnToCmc = 0x2F8, WalkSpeedOff = 0x248, GravityOff = 0x1C0, JumpOff = 0x250,
                     PawnToController = 0x108, MoveModeOff = 0x201, VelocityOff = 0x160, VelocitySize = 12,
                     CtrlRotOff = 0x2A0, CtrlRotSize = 12,
                 }))
            data.Add("StandaloneTrainer." + e.Description, e.Script);
        return data;
    }

    private static List<string> GeneratorsFed() => EveryGeneratedScript()
        .Select(r => r.Data.Item1.Split('.')[0]).Distinct().ToList();

    /// <summary>The list above names its rows after the generator, so one that nobody added to it fails here. The names
    /// come from the assembly: a generator in any file counts.</summary>
    [Fact]
    public void Every_script_generator_is_in_the_list()
    {
        const string suffix = "ScriptGenerator";
        var all = typeof(TeleportScriptGenerator).Assembly.GetTypes()
            .Where(t => !t.IsNested && t.Name.EndsWith(suffix, StringComparison.Ordinal))
            .Select(t => t.Name[..^suffix.Length]).ToList();

        Assert.True(all.Count >= 19, $"only {all.Count} generators found: the search itself is broken");
        Assert.Equal(all.Order(StringComparer.Ordinal), GeneratorsFed().Order(StringComparer.Ordinal));
    }

    /// <summary>A Lua local does not cross from [ENABLE] to [DISABLE], so each block that logs declares the gate itself,
    /// and before its first use.</summary>
    [Theory]
    [MemberData(nameof(EveryGeneratedScript))]
    public void Every_block_that_logs_declares_its_own_gate(string name, string script)
    {
        int at = script.IndexOf("[DISABLE]", StringComparison.Ordinal);
        string[] blocks = at < 0 ? [script] : [script[..at], script[at..]];
        foreach (var block in blocks)
        {
            int use = block.IndexOf("dbg(", StringComparison.Ordinal);
            if (use < 0) continue;
            int gate = block.IndexOf("DEBUG = ", StringComparison.Ordinal);
            Assert.True(gate >= 0 && gate < use, $"{name}: a block calls dbg() without declaring DEBUG before it");
        }
    }

    /// <summary>The Lua Engine window is closed only when the run was quiet: a close no DEBUG test guards hides the log
    /// of a user who asked for one.</summary>
    [Theory]
    [MemberData(nameof(EveryGeneratedScript))]
    public void Every_close_of_the_lua_window_is_behind_the_debug_gate(string name, string script)
    {
        var lines = script.Split('\n');
        for (int i = 0; i < lines.Length; i++)
        {
            if (!lines[i].Contains(CeLuaHygiene.CloseCall, StringComparison.Ordinal)) continue;
            string near = string.Join('\n', lines[Math.Max(0, i - 2)..(i + 1)]);
            Assert.True(near.Contains("DEBUG == 0", StringComparison.Ordinal),
                $"{name}: line {i + 1} closes the Lua Engine window whatever DEBUG is:\n{near}");
        }
    }

    [Fact]
    public void Movement_gravity_direction_gates_state_print_and_closes()
    {
        var s = MovementScriptGenerator.GenerateGravityDirection(0, 0, -1);

        Assert.Contains("local DEBUG = UE5_DEBUG or 0", s);
        Assert.Contains("dbg('[Movement] Gravity Direction", s);
        OnlyTheLostOffIsPrinted(s, "Movement");
        Assert.Contains(CeLuaHygiene.CloseCall, s);
    }

    [Fact]
    public void Teleport_momentary_gates_code_print_and_closes_when_no_error()
    {
        var s = TeleportScriptGenerator.Generate(TeleportScriptGenerator.Action.Save, 0);

        Assert.Contains("local DEBUG = UE5_DEBUG or 0", s);
        Assert.Contains("dbg('[Teleport]", s);
        Assert.DoesNotContain("print('[Teleport]", s);
        // Momentary: closes inside the deferred self-untick, gated on no error.
        Assert.Contains("local hadError = false", s);
        Assert.Contains("if DEBUG == 0 and not hadError then " + CeLuaHygiene.CloseCall + " end", s);
        // The marker-on-another-map failure sets hadError (keeps window open).
        Assert.Contains("hadError = true", s);
        Assert.DoesNotContain("\r", s);
    }

    [Theory]
    [InlineData(TeleportScriptGenerator.Action.Save)]
    [InlineData(TeleportScriptGenerator.Action.GetPose)]
    [InlineData(TeleportScriptGenerator.Action.BugIt)]
    public void Teleport_pose_reading_actions_warn_on_a_parent_relative_pose(TeleportScriptGenerator.Action action)
    {
        // [W2-MARKER-PARENTREL] mailbox half: the pose block's flags byte (paramsData[178], contract 4) says the pose came
        // from the raw parent-relative fallback. The pose card's "do not save these" must reach CE too -- the record
        // must say so, and keep its window open like every other genuine problem.
        var s = TeleportScriptGenerator.Generate(action, 0);
        var read = s.IndexOf("readBytes(mb + 0x3DA, 1, true)", StringComparison.Ordinal);
        Assert.True(read >= 0, "the record must read paramsData[178]");
        var warn = s.IndexOf("PARENT-RELATIVE", read, StringComparison.Ordinal);
        Assert.True(warn > read, "and name the parent-relative read after it");
        var flag = s.LastIndexOf("hadError = true", warn, StringComparison.Ordinal);
        Assert.True(flag > read, "the warning must set hadError, or the window closes on it");
    }

    [Fact]
    public void Teleport_recall_does_not_read_the_pose_flags()
    {
        // The control: RECALL writes no pose block.
        Assert.DoesNotContain("0x3DA", TeleportScriptGenerator.Generate(TeleportScriptGenerator.Action.Recall, 0));
    }

    [Fact]
    public void Teleport_clear_all_gates_print_and_closes()
    {
        var s = TeleportScriptGenerator.Generate(TeleportScriptGenerator.Action.ClearAll);

        Assert.Contains("local DEBUG = UE5_DEBUG or 0", s);
        Assert.Contains("dbg('[Teleport] all markers cleared')", s);
        // The close is gated on hadError: unconditional, it would let a mailbox timeout
        // while clearing markers shut the window on its own error message. The success
        // line is gated too: "all markers cleared" must not be
        // printed by a run where one of the three slots timed out.
        Assert.Contains("if DEBUG == 0 and not hadError then " + CeLuaHygiene.CloseCall + " end", s);
        Assert.Contains("if not hadError then dbg('[Teleport] all markers cleared') end", s);
        Assert.DoesNotContain("then break end", s);
    }

    [Fact]
    public void Teleport_clear_all_reads_the_RESULT_back_not_just_the_status()
    {
        // ⛔ THE GAP THIS PINS. The test above gates the success line on `hadError` — but
        // `hadError` is set only by the shared wait's TIMEOUT/busy paths, and a command that
        // FAILED does not time out. `Mimic.cpp`'s SetError writes the negative code to `result`
        // and THEN sets `status = STATUS_DONE`, while `CeLuaHygiene.AppendMailboxWait` polls
        // `OffStatus` only — so a rejected CMD_TELEPORT satisfies that wait exactly like a
        // successful one, and without the result read this row would auto-close the Lua Engine
        // window and untick as if it had worked.
        //
        // The single-op arm of this same generator re-reads the result too. Asserting the READ,
        // not the message, because the message can be right while the read is missing.
        var s = TeleportScriptGenerator.Generate(TeleportScriptGenerator.Action.ClearAll);

        Assert.Contains("local code = readInteger(mb + " + CeMailboxLayout.OffResult + ", true)", s);
        Assert.Contains("if not hadError and code ~= 0 then", s);
        // ⚠ And the failure must be REPORTED, not merely flagged: a silent hadError would
        // suppress the success line and the close, leaving the user with no idea why.
        Assert.Contains("was NOT cleared", s);
    }

    [Fact]
    public void Every_generator_carries_the_project_url()
    {
        const string url = "https://github.com/bbfox0703/UE5CEDumper";
        Assert.Equal(url, CeLuaHygiene.AttributionUrl);
        Assert.Contains(url, ProtectionScriptGenerator.Generate());
        Assert.Contains(url, DebugCameraScriptGenerator.Generate());
        Assert.Contains(url, MovementScriptGenerator.Generate(MovementScriptGenerator.Knob.WalkSpeed, 150.0));
        Assert.Contains(url, TeleportScriptGenerator.Generate(TeleportScriptGenerator.Action.Save, 0));
    }

    [Fact]
    public void Baked_carries_preamble_and_debug_gated_close()
    {
        var s = BakedScriptGenerator.Generate(
            "PlayerCharacter", "AddMoney", 5,
            new[] { new BakedParamValue("Amount", "IntProperty", 4, 0, "1000") });

        Assert.Contains("local DEBUG = UE5_DEBUG or 0", s);
        // Silent-on-success close is gated on DEBUG too -- and on no template warning ([INVOKE-NONSTATIC-ON-CDO]).
        Assert.Contains("if ok and not warn and DEBUG == 0 then", s);
        Assert.Contains(CeLuaHygiene.CloseCall, s);
    }

    [Fact]
    public void Freeze_gates_started_stopped_prints_and_closes_both_blocks()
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
        var s = FreezeScriptGenerator.Generate(p);

        Assert.Contains("local DEBUG = UE5_DEBUG or 0", s);
        Assert.Contains("dbg('[Freeze] Started:", s);
        Assert.Contains("dbg('[Freeze] Stopped:", s);
        Assert.DoesNotContain("print('[Freeze] Started:", s);
        Assert.DoesNotContain("print('[Freeze] Stopped:", s);
        // Both ENABLE (start) and DISABLE (stop) close on a clean, DEBUG-off run.
        var closes = s.Split(CeLuaHygiene.CloseCall).Length - 1;
        Assert.Equal(2, closes);
        // Real errors still surface via showMessage (and skip the close).
        Assert.Contains("showMessage('[Freeze]", s);
    }

    // ── NormalizeTableFilePayload: [FREEZEINJECT-CRLF-2026-08-20] ────────────

    /// <summary>
    /// CE stores a table file LF-normalised and the post-write check compares against
    /// that, so a CRLF payload made a SUCCESSFUL write report
    /// "wrote 58345, stream has 57208" — exactly the 1,137 CRLF endings in the freeze
    /// helper. Fold before handing it over and the two numbers describe the same thing.
    /// </summary>
    [Theory]
    [InlineData("a\r\nb", "a\nb")]
    [InlineData("a\nb", "a\nb")]                 // already LF: unchanged
    [InlineData("a\rb", "a\nb")]                 // lone CR folds too
    [InlineData("a\r\n\r\nb", "a\n\nb")]
    [InlineData("", "")]
    [InlineData(null, "")]
    public void NormalizeTableFilePayload_FoldsEveryEndingToLf(string? input, string expected)
        => Assert.Equal(expected, CeLuaHygiene.NormalizeTableFilePayload(input));

    [Fact]
    public void NormalizeTableFilePayload_LeavesNoCarriageReturn_AndIsIdempotent()
    {
        const string mixed = "one\r\ntwo\rthree\nfour\r\n";
        var once = CeLuaHygiene.NormalizeTableFilePayload(mixed);
        Assert.DoesNotContain('\r', once);
        // Idempotent: re-normalising must not change it again, or a double-applied
        // pipeline would quietly alter the payload.
        Assert.Equal(once, CeLuaHygiene.NormalizeTableFilePayload(once));
    }

    /// <summary>
    /// The byte-count identity: one character fewer per CRLF. Guards the ARITHMETIC the
    /// normalisation rests on, independently of what the checkout produces.
    /// </summary>
    [Fact]
    public void NormalizeTableFilePayload_LengthDropsByExactlyTheCrlfCount()
    {
        var crlf = string.Concat(System.Linq.Enumerable.Repeat("line\r\n", 1137));
        var lf = CeLuaHygiene.NormalizeTableFilePayload(crlf);
        Assert.Equal(crlf.Length - 1137, lf.Length);
    }

    // [R7-C-04] GodMode's [W2-CEGEN-MODAL] shape: an untick never puts a modal over the game, and a failed tick's
    // deferred untick (which runs [DISABLE]) shows no SECOND dialog.
    [Fact]
    public void SeeThrough_Disable_block_never_pops_a_modal()
    {
        var s = SeeThroughScriptGenerator.Generate();
        var disable = s[s.IndexOf("[DISABLE]", System.StringComparison.Ordinal)..];
        Assert.DoesNotContain("showMessage", disable);
        Assert.Contains("dbg('[SeeThrough", disable);   // a DEBUG session still sees why it gave up
    }

    // The control: ticking still announces and unticks its bails -- the quiet path is [DISABLE]-only.
    [Fact]
    public void SeeThrough_Enable_block_still_announces_and_unticks_its_bails()
    {
        var s = SeeThroughScriptGenerator.Generate();
        var enable = s[..s.IndexOf("[DISABLE]", System.StringComparison.Ordinal)];
        Assert.Contains("g_invokeMailbox not found", enable);
        Assert.Contains("showMessage", enable);
        Assert.Contains("memrec.Active = false", enable);
    }
}
