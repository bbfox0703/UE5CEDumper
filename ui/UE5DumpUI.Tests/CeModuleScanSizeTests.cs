using System.Linq;
using System.Text.RegularExpressions;
using UE5DumpUI.Models;
using UE5DumpUI.Services;
using UE5DumpUI.ViewModels;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// [CE75-MODULE-SIZE] Cheat Engine's <c>enumModules()</c> entries have a <c>Size</c> from 7.6 on; on 7.5 the size comes
/// from <c>getModuleSize</c>, whose names are UTF-8. The whole [ENABLE] block of every script that scans a module for
/// an AOB runs on CE's Lua VM against each shape, and must scan exactly the game's module and register the symbol.
/// </summary>
public class CeModuleScanSizeTests
{
    private const string Aob = "48 8B 1D ?? ?? ?? ??";

    private const string Stubs = """
        local NAME = 'Game-Win64-Shipping.exe'
        local BIG5, UTF8 = '\185C\192\184-Win64-Shipping.exe', '\233\129\138\230\136\178-Win64-Shipping.exe'
        local BASE, SIZE = 0x140000000, 0x5000
        local game, sizes = { Name = NAME, Address = BASE, Size = SIZE }, {}
        local scans, symbols, said = {}, {}, {}
        process = 'cheatengine-x86_64.exe'
        function getOpenedProcessID() return 4242 end
        function synchronize(f, ...) return f(...) end
        function enumModules() return { game, { Name = 'ntdll.dll', Address = 0x7FF800000000, Size = 0x1000 } } end
        function getModuleSize(n) if sizes[n] then return sizes[n] end end      -- CE returns no value for a name it lacks
        function ansiToUTF8(s) if s == BIG5 then return UTF8 end return s end
        function createMemScan() return { waitTillDone = function() end, destroy = function() end,
          firstScan = function(...) local a = { ... } scans[#scans + 1] = { a[6], a[7] } end } end
        function createFoundList() return { initialize = function() end, getCount = function() return 1 end,
          destroy = function() end, [0] = '140001000' } end
        function registerSymbol(n, a) symbols[#symbols + 1] = a end
        function unregisterSymbol() end
        function registerLuaFunctionHighlight() end
        function readInteger() return 0x10 end
        function readQword() return 0 end
        function getLuaEngine() return { Close = function() end } end
        function showMessage(m) said[#said + 1] = tostring(m) end
        function print(...) said[#said + 1] = table.concat({ ... }, ' ') end
        """;

    private const string Scanned = """
        assert(ok, tostring(err))
        assert(#scans == 1, #scans .. ' scans: ' .. table.concat(said, ' | '))
        assert(scans[1][1] == BASE and scans[1][2] == BASE + SIZE,
               string.format('scanned %X to %X', scans[1][1], scans[1][2]))
        assert(symbols[1] == 0x140001000 + 0x10 + 7, 'the symbol is not registered at the scanned address')
        io.write('OK')
        """;

    public static TheoryData<string> Scripts => new() { "trainer", "export", "GWorld walk" };

    private static string EnableLua(string which)
    {
        string script = which switch
        {
            "trainer" => StandaloneTrainerScriptGenerator.Generate(new TrainerOffsets
            {
                Chain = { new TrainerChainHop { Field = "OwningGameInstance", Offset = 0x1B8, Deref = true } },
                GWorldAob = Aob, GWorldAobPos = 3, GWorldAobLen = 7,
            })[0].Script,
            "export" => CeXmlExportService.ExtractAssemblerScript(CeXmlExportService.GenerateAobWrappedXml(
                "World", new[] { new BreadcrumbItem { Address = "0xA", Label = "World", FieldName = "World" } },
                new List<LiveFieldValue> { new() { Name = "X", TypeName = "FloatProperty", Offset = 0, Size = 4 } },
                aob: Aob, aobPos: 3, aobLen: 7, moduleName: "Game-Win64-Shipping.exe")),
            _ => CeXmlExportService.ExtractAssemblerScript(CeXmlExportService.GenerateGWorldWalkedSymbolXml(
                "BP_Test",
                new List<BreadcrumbItem>
                {
                    new() { Address = "0x1000", Label = "GWorld", FieldName = "GWorld" },
                    new() { Address = "0x2000", Label = "PersistentLevel", FieldName = "PersistentLevel",
                            FieldOffset = 0x30, IsPointerDeref = true },
                },
                useAob: true, aob: Aob, aobPos: 3, aobLen: 7, gworldSlotAddr: "")),
        };
        var block = Regex.Match(script, @"\[ENABLE\]\s*\{\$lua\}(.*?)\{\$asm\}", RegexOptions.Singleline);
        Assert.True(block.Success, $"{which}: no [ENABLE] Lua block");
        return block.Groups[1].Value;
    }

    private static void Run(string which, string setup, string asserts)
    {
        var (exit, output) = CeLua53Host.Run(
            Stubs + "\n" + setup + "\nlocal ok, err = pcall(function()\n" + EnableLua(which) + "\nend)\n" + asserts);
        Assert.True(exit == 0 && output.Contains("OK"), $"{which}: {output}");
    }

    [Theory, MemberData(nameof(Scripts))]
    public void ScansTheModule_WhenTheModuleListHasItsSize(string which) => Run(which, "", Scanned);

    [Theory, MemberData(nameof(Scripts))]
    public void ScansTheModule_WhenOnlyGetModuleSizeKnowsItsSize(string which) =>
        Run(which, "game.Size = nil sizes[NAME] = SIZE", Scanned);

    [Theory, MemberData(nameof(Scripts))]
    public void AsksForTheSize_UnderTheUtf8Name_WhenTheAnsiNameIsUnknown(string which) =>
        Run(which, "game.Name, game.Size = BIG5, nil sizes[UTF8] = SIZE", Scanned);

    /// <summary>A table enabled earlier in the session can have left a scan helper of its own under a global name.</summary>
    [Theory, MemberData(nameof(Scripts))]
    public void AHelperAnotherTableDefined_IsNeitherCalledNorReplaced(string which) =>
        Run(which, """
            local theirs = function() error('another table\'s helper was called') end
            AOBScanModuleUE = theirs
            """, "assert(AOBScanModuleUE == theirs, 'another table\\'s helper was replaced')\n" + Scanned);

    [Theory, MemberData(nameof(Scripts))]
    public void WithNoSizeAtAll_ItSaysSo_ScansNothing_AndStaysUnticked(string which) =>
        Run(which, "game.Size = nil", """
            assert(not ok, 'the record would be ticked')
            assert(tostring(err):find('size of ' .. NAME, 1, true), tostring(err))
            assert(table.concat(said, '|'):find('size of ' .. NAME, 1, true), 'nothing told the user')
            assert(#scans == 0 and #symbols == 0, 'something was scanned or registered')
            io.write('OK')
            """);
}
