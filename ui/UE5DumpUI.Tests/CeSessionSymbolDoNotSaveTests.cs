using System.Collections.Generic;
using System.Linq;
using UE5DumpUI.Models;
using UE5DumpUI.Services;
using UE5DumpUI.ViewModels;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// [CE-SYMBOL-DONOTSAVE] Every symbol our CE Lua registers holds an address that lasts one game session: an AOB hit,
/// a walked pointer, a buffer. CE writes a symbol into the saved table's UserdefinedSymbols unless registerSymbol's
/// third argument is true, and loads it back at that address, so after a restart a child record reads the old
/// session's memory instead of showing ?? until the parent is ticked again. Each generator's emitted text is checked
/// call by call; <see cref="PointerPanelAobMakerTests"/> runs one of them on CE's own Lua VM.
/// </summary>
public class CeSessionSymbolDoNotSaveTests
{
    /// <summary>The argument lists of every <c>registerSymbol(...)</c> call in a script, split at top-level commas.
    /// Comment lines are skipped; <c>unregisterSymbol</c> is not a match.</summary>
    internal static List<string[]> RegisterCalls(string script)
    {
        var calls = new List<string[]>();
        foreach (var raw in script.Replace("\r\n", "\n").Split('\n'))
        {
            var line = raw.TrimStart();
            if (line.StartsWith("--", System.StringComparison.Ordinal)) continue;
            int at = 0;
            while ((at = line.IndexOf("registerSymbol(", at, System.StringComparison.Ordinal)) >= 0)
            {
                bool un = at > 0 && char.IsLetter(line[at - 1]);
                int open = at + "registerSymbol".Length;
                at = open + 1;
                if (un) continue;
                int depth = 0, start = open + 1;
                var args = new List<string>();
                for (int i = open; i < line.Length; i++)
                {
                    char c = line[i];
                    if (c == '(') depth++;
                    else if (c == ')' && --depth == 0) { args.Add(line[start..i].Trim()); break; }
                    else if (c == ',' && depth == 1) { args.Add(line[start..i].Trim()); start = i + 1; }
                }
                calls.Add(args.ToArray());
            }
        }
        return calls;
    }

    private static void EveryRegisterIsSessionOnly(string script, int atLeast)
    {
        var calls = RegisterCalls(script);
        Assert.True(calls.Count >= atLeast, $"expected at least {atLeast} registerSymbol call(s), found {calls.Count}");
        foreach (var args in calls)
        {
            Assert.True(args.Length == 3 && args[2] == "true",
                $"registerSymbol({string.Join(", ", args)}) leaves the symbol in the saved table");
        }
    }

    [Fact]
    public void Control_TheCallFinderSeesTwoArgumentsAndSkipsUnregisterAndComments()
    {
        var calls = RegisterCalls("-- registerSymbol('c', 1)\nregisterSymbol('a', f(1, 2))\nunregisterSymbol('a')\n"
                                  + "  x = registerSymbol(n, a, true)");
        Assert.Equal(2, calls.Count);
        Assert.Equal(new[] { "'a'", "f(1, 2)" }, calls[0]);
        Assert.Equal(new[] { "n", "a", "true" }, calls[1]);
    }

    [Fact]
    public void AdjustedSymbolScript_RegistersForThisSessionOnly()
        => EveryRegisterIsSessionOnly(
            AdjustedSymbolScriptGenerator.Generate("gobjects_addr", "Game.exe", "48 8B 05 ?? ?? ?? ??", 3, 7, -0x10), 1);

    // [ADJSYM-SHARED-2026-12-29] A second push makes a second record of the one symbol name.
    [Fact]
    public void UntickingOneOfTwoAdjustedSymbolRecords_LeavesTheOthersSymbol()
    {
        string script = AdjustedSymbolScriptGenerator.Generate("gobjects_addr", "Game.exe", "48 8B 05 ?? ?? ?? ??", 3, 7, -0x10);
        string Block(string head) => System.Text.RegularExpressions.Regex.Match(script, head + @"\]\n\{\$lua\}\n(.*?)\n\{\$asm\}",
            System.Text.RegularExpressions.RegexOptions.Singleline).Groups[1].Value;
        var (exit, o) = CeLua53Host.Run($$"""
            local SYM, hit = {}, 0x1000
            function AOBScanModuleUnique() return hit end
            function readInteger() return 0x100 end
            function getAddressSafe(n) return SYM[n] end
            function registerSymbol(n, a) SYM[n] = a end
            function unregisterSymbol(n) SYM[n] = nil end
            function synchronize(f) f() end
            function getLuaEngine() return { Close = function() end } end
            local rows = {}
            function getAddressList() return { getMemoryRecordByID = function(id) return rows[id] end } end
            local function run(src, id) return pcall(assert(load('local syntaxcheck,memrec=...\n' .. src)), false, rows[id]) end
            local function on(id)
              rows[id] = rows[id] or { ID = id, Script = [==[{{script}}]==] }
              local ok = run([==[{{Block(@"\[ENABLE")}}]==], id)
              rows[id].Active = ok
              return ok
            end
            local function off(id) assert(run([==[{{Block(@"\[DISABLE")}}]==], id)) rows[id].Active = false end
            on(1) on(2) off(1)
            io.write(tostring(SYM.gobjects_addr), ' ')
            off(2)
            io.write(tostring(SYM.gobjects_addr), ' ')
            on(1) hit = nil
            io.write(tostring(on(2)), ' ', tostring(SYM.gobjects_addr), ' ')
            -- the game is restarted: Cheat Engine unticks the row and runs no [DISABLE]
            hit = 0x1000 rows[1].Active = false
            on(1) off(1)
            io.write(tostring(SYM.gobjects_addr), ' ')
            -- File > Open: the row is gone, and the new table's has another ID
            on(1) rows = {}
            on(7) off(7)
            io.write(tostring(SYM.gobjects_addr))
            """);
        Assert.True(exit == 0, o);
        Assert.Equal((0x1000 + 7 + 0x100 - 0x10) + " nil false " + (0x1000 + 7 + 0x100 - 0x10) + " nil nil", o.Trim());
    }

    [Theory]
    [InlineData(PointerQueryScriptGenerator.Target.GWorld, 1)]
    [InlineData(PointerQueryScriptGenerator.Target.GameEngine, 2)]   // the slot or the buffer, and the buffer's marker
    public void PointerQueryScript_RegistersForThisSessionOnly(PointerQueryScriptGenerator.Target target, int atLeast)
        => EveryRegisterIsSessionOnly(PointerQueryScriptGenerator.Generate(target), atLeast);

    [Fact]
    public void StandaloneTrainerSetup_RegistersForThisSessionOnly()
    {
        var setup = StandaloneTrainerScriptGenerator.Generate(new TrainerOffsets
        {
            Chain = { new TrainerChainHop { Field = "OwningGameInstance", Offset = 0x1B8, Deref = true } },
            Module = "Game.exe", GWorldAob = "48 8B 1D ?? ?? ?? ??", GWorldAobPos = 3, GWorldAobLen = 7,
        })[0].Script;
        EveryRegisterIsSessionOnly(setup, 1);
    }

    [Fact]
    public void CopyCeXmlAobRecord_RegistersForThisSessionOnly()
        => EveryRegisterIsSessionOnly(CeXmlExportService.GenerateAobWrappedXml(
            "World", new[] { new BreadcrumbItem { Address = "0xA", Label = "World", FieldName = "World" } },
            new List<LiveFieldValue> { new() { Name = "X", TypeName = "FloatProperty", Offset = 0, Size = 4 } },
            aob: "48 8B 1D ?? ?? ?? ??", aobPos: 3, aobLen: 7, moduleName: "Game-Win64-Shipping.exe"), 1);

    public static IEnumerable<object[]> GWorldWalkModes() => new[]
    {
        new object[] { "aob", true, "48 8B 1D ?? ?? ?? ??", "", "" },
        new object[] { "hardcoded", false, "", "0x7FF61234ABCD", "" },
        new object[] { "export", false, "", "", "?GWorld@@3VUWorldProxy@@A" },
    };

    [Theory]
    [MemberData(nameof(GWorldWalkModes))]
    public void CeAaScriptGWorldWalk_RegistersBothSymbolsForThisSessionOnly(
        string mode, bool useAob, string aob, string slot, string export)
    {
        var spine = new List<BreadcrumbItem>
        {
            new() { Address = "0x1000", Label = "GWorld", FieldName = "GWorld" },
            new() { Address = "0x2000", Label = "PersistentLevel", FieldName = "PersistentLevel",
                    FieldOffset = 0x30, IsPointerDeref = true },
        };
        var xml = CeXmlExportService.GenerateGWorldWalkedSymbolXml("BP_Test", spine, useAob: useAob,
            aob: aob, aobPos: useAob ? 3 : 0, aobLen: useAob ? 7 : 0, gworldSlotAddr: slot, gworldExport: export);
        Assert.False(string.IsNullOrEmpty(mode));
        EveryRegisterIsSessionOnly(xml, 2);   // the GWorld base and the leaf
    }
}
