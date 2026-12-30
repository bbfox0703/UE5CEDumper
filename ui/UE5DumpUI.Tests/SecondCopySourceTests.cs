using System.Text.RegularExpressions;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// [DUMPER-SECOND-COPY-AUTOSTART] Two copies of the dumper in one game process: the later copy takes over. Which copy
/// is retired, when a mailbox is served, what it says afterwards, and where an export call goes
/// are unit-tested in dll_helpers_test (Land.h), and Land.cpp's hand-off, its waits, its locks and the mailbox it takes
/// are land_handoff_test's; what the entry point's own start does about another copy is heiter_entry_test's. What
/// a copy starts, stops and refuses is frieren_export_test's START to WAIT blocks; Mimic.cpp's -- the mailboxes the poller serves, what a stop
/// leaves in them -- is mimic_mailbox_test's LIFECYCLE and BOX blocks.
/// </summary>
public sealed class SecondCopySourceTests
{
    private static string DllSrc(string file) =>
        File.ReadAllText(NumericInputCoercionTests.RepoFile("dll/src/" + file)).Replace("\r\n", "\n");

    /// <summary>Comments and string literals removed: only code is left.</summary>
    private static string CodeOnly(string s)
    {
        s = Regex.Replace(s, @"/\*.*?\*/", " ", RegexOptions.Singleline);
        s = string.Join('\n', s.Split('\n').Select(l =>
        {
            bool inStr = false;
            for (int i = 0; i + 1 < l.Length; i++)
            {
                char ch = l[i];
                if (ch == '\\' && inStr) { i++; continue; }
                if (ch == '"') inStr = !inStr;
                else if (!inStr && ch == '/' && l[i + 1] == '/') return l[..i];
            }
            return l;
        }));
        return Regex.Replace(s, "\"(?:\\\\.|[^\"\\\\\\n])*\"", "\"\"");
    }

    private static string FunctionBody(string code, string signatureStart)
    {
        int def = code.IndexOf(signatureStart, StringComparison.Ordinal);
        Assert.True(def >= 0, $"{signatureStart} not found in the source -- re-point this pin");
        int open = code.IndexOf('{', def);
        int depth = 0, close = open;
        for (; close < code.Length; close++)
        {
            if (code[close] == '{') depth++;
            else if (code[close] == '}' && --depth == 0) break;
        }
        return code[open..(close + 1)];
    }

    private static void InOrder(string body, string what, params string[] parts)
    {
        int at = -1;
        foreach (string p in parts)
        {
            int next = body.IndexOf(p, at + 1, StringComparison.Ordinal);
            Assert.True(next > at, $"{what}: '{p}' is missing or out of order");
            at = next;
        }
    }

    private static IReadOnlyList<string> DeclaredExports() =>
        Regex.Matches(CodeOnly(DllSrc("Frieren.h")), @"__declspec\(dllexport\)[^;(]*?\b(UE5_\w+)\s*\(")
            .Select(m => m.Groups[1].Value).ToList();

    /// <summary>The exports a copy that handed over does NOT forward: the yield itself begins the hand-off, and its
    /// shutdown and pipe stop do nothing there -- a CE untick reaching it must not stop the copy that took over, which
    /// that record never started (a record stops only what it started). The hidden-actor hand-over is answered from
    /// this copy's own record, for the copy it would be forwarded to.</summary>
    private static readonly string[] NotForwarded =
        { "UE5_YieldToLaterCopy", "UE5_Shutdown", "UE5_StopPipeServer", "UE5_HandOverHiddenActors" };

    /// <summary>The class walk's state is the copy's own, so a walk begun here finishes here.</summary>
    private static readonly string[] ForwardedUnlessWalkOpen = { "UE5_WalkClassGetField", "UE5_WalkClassEnd" };

    /// <summary>A copy that handed over passes every other C ABI call to the copy that took over, so a CE script that
    /// resolved the earlier copy's export reaches the live one. The first statement names the export EXACTLY: a prefix
    /// match would let LAND_FORWARD(UE5_AutoStartBlocking) pass inside a UE5_AutoStart that never forwards.</summary>
    [Fact]
    public void EveryExportForwardsOnceYielded_ButTheFourThatMustNot()
    {
        string frieren = CodeOnly(DllSrc("Frieren.cpp"));
        var exports = DeclaredExports();
        Assert.True(exports.Count >= 60, $"Frieren.h declares {exports.Count} exports -- the pattern lost them");
        foreach (string name in NotForwarded) Assert.Contains(name, exports);
        foreach (string name in exports)
        {
            var def = Regex.Match(frieren, @"^(?:extern """" )?[A-Za-z_][\w \*:]*?\b" + name +
                                           @"\s*\((?:[^()]|\([^()]*\))*\)\s*\{", RegexOptions.Multiline);
            Assert.True(def.Success, $"{name} has no definition in Frieren.cpp -- re-point this pin");
            string body = FunctionBody(frieren, def.Value);
            string first = body[1..].TrimStart();
            if (NotForwarded.Contains(name))
                Assert.DoesNotContain("LAND_FORWARD", body);
            else if (name == "UE5_WalkClassBegin")
            {
                // A forwarded Begin first closes a walk left open here.
                Assert.StartsWith("if (Land::Forwards(Land::State()))", first);
                InOrder(body, name, "s_walkCache = ClassInfo{}", "s_walkOpenHere.store(false",
                        "LAND_FORWARD(UE5_WalkClassBegin, uclassAddr)");
            }
            else if (ForwardedUnlessWalkOpen.Contains(name))
                Assert.Matches(@"^LAND_FORWARD_UNLESS\(s_walkOpenHere\.load\([^)]*\),\s*" + name + @"\s*[,)]", first);
            else
                Assert.Matches(@"^LAND_FORWARD\(" + name + @"\s*[,)]", first);
        }
    }

    /// <summary>Every mailbox handler answers in the mailbox its command came from: mimic_mailbox_test's BOX sends
    /// each command to another mailbox while this copy's own holds a decoy, and WINDOW / LIFECYCLE drive the poller.
    /// What stays here, and why: the rule that only the export, the poller's own-mailbox steps, StopThread's clear and
    /// GetAddress name this copy's mailbox covers a handler added later before BOX has a row for it; the mirror is
    /// written before the serve within one pass, which no test can see apart; and s_box is per thread, which only two
    /// pollers racing would show.</summary>
    [Fact]
    public void MailboxHandlersAnswerThroughBox()
    {
        string mimic = CodeOnly(DllSrc("Mimic.cpp"));
        Assert.DoesNotMatch(@"\bg_invokeMailbox\.",
                            Regex.Replace(mimic, @"g_invokeMailbox\.initState\s*[,)]", "OWN_STATE)"));
        string poller = FunctionBody(mimic, "static void PollingThreadBody() {");
        // Each adopted mailbox says this copy's state -- strictly, for a copy that cannot forward -- before it is served.
        InOrder(poller, "the adopted mailboxes", "s_adopted[slot].load(", "box->initState = Land::MirroredState(g_invokeMailbox.initState,",
                "s_adoptedForwards[slot].load(", "ServeOne(box, warnedThrow)");
        // One poller's mailbox is not another's: a copy can run two (a stop that gave up, then a restart).
        Assert.Contains("static thread_local MailboxData* s_box", mimic);
    }

    /// <summary>The layout pin holds whatever MAILBOX_LAYOUT_SINCE says: moving it fails the build until the pin is
    /// restated for the new layout (a conditional pin would switch itself off).</summary>
    [Fact]
    public void TheMailboxLayoutPinIsUnconditional()
    {
        string h = CodeOnly(DllSrc("Mimic.h"));
        Assert.Matches(@"static_assert\(MAILBOX_LAYOUT_SINCE == 3 &&\s*\(?sizeof\(MailboxData\) == 0x730", h);
        Assert.DoesNotContain("MAILBOX_LAYOUT_SINCE != 3", h);
    }

    /// <summary>A copy whose magic a later copy cleared (it could not serve that mailbox) is named as a take-over, with
    /// advice that works: re-injecting or re-ticking resolves the same copy again. The branch comes before the
    /// stale-address one, in the generated check and in both Lua helpers.</summary>
    [Fact]
    public void TheContractChecksNameATakeOver()
    {
        var sb = new System.Text.StringBuilder();
        UE5DumpUI.Services.CeLuaHygiene.AppendContractCheck(sb, "T");
        string gen = sb.ToString();
        InOrder(gen, "the generated contract check", "if _cmagic == 0 then", "_tm >= 1 and _tc >= _tm",
                "another copy of UE5Dumper took over this game process",
                // Either copy can be the stale one: the later copy takes over even when it is older.
                "of the two copies is out of date", "the proxy DLL in the game folder or the DLL injected later",
                "if _cmagic ~= ");
        foreach (string helper in new[] { "ue5_invoke_helper.lua", "ue5_freeze_helper.lua" })
        {
            string lua = File.ReadAllText(NumericInputCoercionTests.RepoFile("scripts/" + helper)).Replace("\r\n", "\n");
            InOrder(lua, helper, "if magic == 0 then", "m >= 1 and c >= m", "another copy of UE5Dumper took over this game process",
                    "one of the two copies is out of date", "if magic ~= 1127564629 then");
        }
    }

    /// <summary>The yield is listed in all four proxy .def files. A proxy exports it either way -- every proxy links the
    /// shared objects, and /DEF merges with __declspec(dllexport) rather than replacing it (ProxyDxgi.def's header) -- so
    /// this is the list check_proxy_exports and CE's getAddress readers see, kept complete.</summary>
    [Fact]
    public void EveryProxyListsTheYield()
    {
        foreach (string def in new[] { "ProxyVersion.def", "ProxyDinput8.def", "ProxyDxgi.def", "ProxyWinmm.def" })
        {
            Assert.Matches(@"(?m)^\s*UE5_YieldToLaterCopy\s*$", DllSrc(def));
            Assert.Matches(@"(?m)^\s*UE5_HandOverHiddenActors\s*$", DllSrc(def));
        }
    }

    /// <summary>[SEETHRU-HANDOFF-LEFTOVER] A deferred restore clears its running flag inside the s_mutex section that
    /// decides its exit, the lock an adoption takes: an adoption then lands before the decision (another pass takes
    /// it) or sees no restore running (and starts one). The rest of the loop is schlacht_seethrough_test's GU, HO, PD
    /// and SD blocks, and PD.05 holds the restore at its "game thread resumed" line while another thread adopts, so a
    /// store moved past that line fails there. A store moved just past the section's closing brace fails nothing:
    /// between the brace and that line no call reaches a fake, so no test can place an adoption inside the window, and
    /// the placement is read here, as for PipePerProcessSourceTests.TheDrain_PopsEachRequestUnderTheQueuesLock.</summary>
    [Fact]
    public void ADeferredRestoreTakesWhatWasAdoptedDuringItsPass()
    {
        string loop = FunctionBody(CodeOnly(DllSrc("Schlacht.cpp")), "void PendingRestoreLoop() {");
        // Each flag store INSIDE the section that decides the exit -- moved after its closing brace, or left to the store
        // at the loop's end, it races an adoption. One regex per section, braces included.
        Assert.Matches(@"std::lock_guard<std::mutex> lk\(s_mutex\);\s*if \(!s_state\.active\) DropGoneLocked\(\);\s*nothingToDo = s_state\.active \|\| " +
                       @"s_state\.hiddenActors\.empty\(\);\s*if \(nothingToDo\) s_pendingRunning\.store\(false\); \}", loop);
        Assert.Matches(@"\{\s*std::lock_guard<std::mutex> lk\(s_mutex\);\s*RecordUnhideLeftoversLocked\(kept\);\s*" +
                       @"done = s_state\.active \|\| s_state\.hiddenActors\.empty\(\);\s*left = s_state\.hiddenActors\.size\(\);\s*" +
                       @"if \(done\) s_pendingRunning\.store\(false\);\s*\}", loop);
    }

    /// <summary>[WRITEMEM-ANY-COPY] The helper is tested elsewhere; this pins the call site, since fern_pipe_test's
    /// MEM.19 has one copy of the dumper in its process, not two. A background client's write_mem asks about every copy's image before it classifies the
    /// range, so a write into the earlier copy's adopted mailbox never reaches the classification.</summary>
    [Fact]
    public void AnAiWriteMemIsRefusedInsideAnyCopysImage()
    {
        string fern = CodeOnly(DllSrc("Fern.cpp"));
        int at = fern.IndexOf("if (conn->background.load() && Macht::RangeInAnyDumperImage(addr, bytes.size()))",
                              StringComparison.Ordinal);
        Assert.True(at > 0, "write_mem's any-copy refusal not found -- re-point this pin");
        int classify = fern.IndexOf("Macht::ClassifyWriteRange(addr, bytes.size())", at, StringComparison.Ordinal);
        Assert.True(classify > at, "the any-copy refusal must precede the classification");
        Assert.Contains("Grimoire::WRITE_MEM_OWN_IMAGE", fern[at..classify]);
        Assert.DoesNotContain("RangeInOwnImage(addr", fern);
    }

}
