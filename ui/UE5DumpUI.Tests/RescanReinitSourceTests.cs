using System.Text.RegularExpressions;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// [RESCAN-DECOY-REINIT] Extra Scan replaces a published GObjects that reads no objects. The choice and the re-init's
/// order are unit-tested in dll_core_test / dll_helpers_test (Genau::PlanRescan, PlanRescanApply,
/// ChooseGObjectsCandidate, ReplaceGObjectsAndReprobe); the commands themselves are fern_pipe_test's RESCAN, and
/// the order of their steps, which one client cannot see, is pinned here from the source; so is a worker's init skip where its test target does not raise the
/// init flag yet. Solitar's God Mode targets are dll_core_test's (GODMODE), and
/// UE5_Init's own recoveries, version and GWorld check are frieren_export_test's DECOY, LADDER and GWORLD.
/// </summary>
public sealed class RescanReinitSourceTests
{
    private static string DllSrc(string file) =>
        File.ReadAllText(NumericInputCoercionTests.RepoFile("dll/src/" + file)).Replace("\r\n", "\n");

    private static string Between(string src, string from, string to)
    {
        int a = src.IndexOf(from, StringComparison.Ordinal);
        Assert.True(a >= 0, $"'{from}' not found");
        int b = src.IndexOf(to, a + from.Length, StringComparison.Ordinal);
        Assert.True(b > a, $"'{to}' not found after '{from}'");
        return src[a..b];
    }

    private static void InOrder(string body, params string[] marks)
    {
        int at = -1;
        foreach (string m in marks)
        {
            int next = body.IndexOf(m, at + 1, StringComparison.Ordinal);
            Assert.True(next > at, $"'{m}' is missing or out of order");
            at = next;
        }
    }

    [Fact]
    public void Rescan_DecidesFromThePublishedPointers_UnderTheInitLock()
    {
        // The decision reads Aura's count, which an apply's scoring moves candidate by candidate: deciding and starting
        // under the lock the apply fence holds keeps a rescan from reading a candidate's count.
        var rescan = Between(DllSrc("Fern.cpp"), "if (cmd == Renge::CMD_RESCAN) {", "if (cmd == Renge::CMD_RESCAN_STATUS) {");
        InOrder(rescan, "if (m_scan.job.Running() || g_initInProgress.load(std::memory_order_acquire)) {",
                "FrierenInit::TryHoldInit()", "if (!initHold.held) {", "return Renge::MakeError(",
                "Genau::PlanRescan(g_cachedGObjects, g_cachedGNames, g_cachedGWorld, Aura::GetCount())",
                "m_rescan.job.TryStart(");
        Assert.Contains("RunRescanBody(plan.seekGObjects, plan.seekGWorld, plan.replace, plan.avoid, plan.maxCandidates)", rescan);
        Assert.Contains("data[\"replacing\"]", rescan);
    }

    [Fact]
    public void RescanJob_KeepsTheFirstHitForAFill_AndCollectsForAReplace()
    {
        // A fill calls ExtraScanGObjects itself: its result is unchanged, and the R7 staging recipes patch that function.
        var body = Between(DllSrc("Fern.cpp"), "void Fern::RunRescanBody(", "std::string Fern::StartWatch(");
        Assert.Contains("Genau::ExtraScanGObjects()", body);
        Assert.Contains("Genau::ExtraScanGObjectsCandidates(avoid, maxCandidates, candidates", body);
        Assert.Contains("m_rescan.result.gobjectsCandidates = candidates;", body);
    }

    [Fact]
    public void ApplyRescan_PlansUnderTheFence_ReplacesInsideIt_AndChecksGWorldAfter()
    {
        var fern = DllSrc("Fern.cpp");
        var apply = Between(fern, "if (cmd == Renge::CMD_APPLY_RESCAN) {", "if (cmd == Renge::CMD_TRIGGER_SCAN) {");
        // A client that drops mid-apply does not cut the re-init short.
        InOrder(apply, "Tot::CancelContextScope immune{Tot::CancelContext{nullptr, true}}", "FrierenInit::BeginApply()");
        // Planned under the fence, after a re-check that no rescan started on another connection since the first one.
        InOrder(apply, "FrierenInit::BeginApply()", "if (m_rescan.job.Running())", "m_rescan.Results()",
                "Genau::PlanRescanApply(", "m_rescan.MarkConsumed();", "FrierenInit::ReplaceDecoyGObjects(",
                "// the init fence ends here", "bool gworldRecovered = false;",
                "kind == Genau::RescanApply::Fill && Aura::GetCount() > 0",
                "FrierenInit::CheckAndRecoverGWorld(\"apply_rescan\")",
                "Flamme::UpdateGObjectsMethod(g_cachedPeHash, \"data_heuristic\")", "data[\"gobjects_outcome\"]");
        // A fill: an empty pool latched UFunction::Func and UEnum names, which its first probe re-detects.
        InOrder(apply, "Aura::Init(g_cachedGObjects);", "Aura::ResetUFunctionFuncDetection();");
        InOrder(apply, "if (!Genau::ValidateAndFixOffsets(g_cachedUEVersion)) {", "Genau::ResetUEnumNamesDetection();",
                "FrierenInit::CorrectVersionStructurally(");
        // A replace ran the probe and the GEngine second pass in its own order: the fill's blocks do not run again.
        Assert.Matches(@"kind != Genau::RescanApply::Replace && g_cachedGObjects && g_cachedGNames\s*&& !DynOff::bOffsetsProbeRan", apply);
        Assert.Contains("if (kind != Genau::RescanApply::Replace && g_cachedGObjects && g_cachedGNames) {", apply);
    }

    [Fact]
    public void VersionWriters_HoldTheInitLock()
    {
        // An override set during a replace's re-init would be overwritten by its climb; a lazy refine computed from a
        // read taken before the replace would bring back the version it replaced.
        var fern = DllSrc("Fern.cpp");
        var over = Between(fern, "if (cmd == Renge::CMD_SET_UE_VERSION_OVERRIDE) {", "json data;\n            data[\"ue_version\"]");
        InOrder(over, "FrierenInit::TryHoldInit()", "if (!initHold.held) {", "return Renge::MakeError(",
                "Ubel::CheckVersionOverrideTail(");
        Assert.Equal(2, Regex.Matches(over, @"g_cachedPreLadderUEVersion\s*=").Count);
    }

    [Fact]
    public void ReassertWorkers_SkipATickWhileAnInitRuns()
    {
        // Routine.h's loop and Dunste's worker reach test targets that do not raise g_initInProgress yet; Schlacht's
        // skip is schlacht_seethrough_test's IG.01.
        var skip = new Regex(@"if \((::)?g_initInProgress\.load\(std::memory_order_acquire\)\) continue;");
        static string Code(string s) => Regex.Replace(s, @"//[^\n]*", "");
        Assert.Matches(skip, Code(Between(DllSrc("Routine.h"), "inline void ReassertLoop(", "\n}\n")));
        Assert.Matches(skip, Code(Between(DllSrc("Dunste.cpp"), "void WorkerLoop() {", "\n}\n")));
    }

    [Fact]
    public void ScanStatus_SaysWhenAnApplyIsSettlingThePool()
    {
        // [MCP-READY-DURING-APPLY] Additive: an init or an apply_rescan holds g_initInProgress outside a scan job, and the
        // MCP server must not read that pool as scanned (McpGameLink.StateFrom).
        var status = Between(DllSrc("Fern.cpp"), "if (cmd == Renge::CMD_SCAN_STATUS) {", "return Renge::MakeResponse(id, data).dump();");
        Assert.Matches(@"data\[""applying""\]\s*=\s*!running && g_initInProgress\.load\(std::memory_order_acquire\);", status);
    }

    [Fact]
    public void AnEnumTableParsedAcrossAReset_IsNotCached()
    {
        // ResetUEnumNamesDetection rewrites the layout a reader may be parsing with; s_enumCache is never erased.
        var resolve = Between(DllSrc("Ubel.cpp"), "static std::string ResolveEnumValue(", "\n}\n");
        InOrder(resolve, "const uint32_t gen = DynOff::UENUM_DETECT_GEN.load(std::memory_order_acquire);",
                "bUEnumNamesDetected.load(", "ParseEnumTable(",
                "if (!tableComplete || DynOff::UENUM_DETECT_GEN.load(std::memory_order_acquire) != gen) {",
                "s_enumCache.emplace(");
        var reset = Between(DllSrc("Genau.cpp"), "void ResetUEnumNamesDetection() {", "\n}\n");
        InOrder(reset, "DynOff::bEnumNamesNewContainer = false;", "DynOff::UENUM_DETECT_GEN.fetch_add(1");
    }
}
