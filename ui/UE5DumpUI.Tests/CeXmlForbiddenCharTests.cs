using System.Collections.Generic;
using System.Linq;
using System.Text;
using System.Text.Json;
using System.Xml.Linq;
using UE5DumpUI.Helpers;
using UE5DumpUI.Models;
using UE5DumpUI.Services;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// [CE-XML-FORBIDDEN-CHARS] A character XML 1.0 forbids -- a control character other than tab, LF and CR, U+FFFE,
/// U+FFFF, a lone surrogate -- in game text must not reach a table: no entity makes it legal, a parser refuses the
/// whole document, and Cheat Engine 7.7 truncates a saved table at one. Each becomes the text <c>\uXXXX</c>.
/// The checks parse with <see cref="XDocument"/>, which refuses such a character as CE's reader does.
/// <see cref="CeXmlEscapingTests"/> covers the metacharacters on the same fixtures.
/// </summary>
public class CeXmlForbiddenCharTests
{
    // A bell, U+FFFE and a high surrogate with no low one after it.
    private const string Bell = "Key\u0007Bell";
    private const string NonChar = "Key￾End";
    private const string LoneHigh = "Key\uD800End";
    private const string LoneLow = "Key\uDC00End";

    private static LiveFieldValue MapWithKey(string key) => new()
    {
        Name = "LootTable",
        TypeName = "MapProperty",
        Offset = 0x50,
        Size = 80,
        MapCount = 1,
        MapKeyType = "StrProperty",
        MapValueType = "IntProperty",
        MapKeySize = 16,
        MapValueSize = 4,
        MapValueOffset = 16,
        MapDataAddr = "0x9000",
        MapElements = new List<ContainerElementValue>
        {
            new() { Index = 0, Key = key, Value = "100", ValueHex = "64000000" },
        },
    };

    private static LiveFieldValue MapWithNameValue(string valueText) => new()
    {
        Name = "ItemNames",
        TypeName = "MapProperty",
        Offset = 0x50,
        Size = 80,
        MapCount = 2,
        MapKeyType = "IntProperty",
        MapValueType = "NameProperty",
        MapKeySize = 4,
        MapValueSize = 8,
        MapValueOffset = 8,
        MapStride = 24,
        MapDataAddr = "0x9000",
        MapElements = new List<ContainerElementValue>
        {
            new() { Index = 0, Key = "1", Value = valueText, ValueHex = "0100000000000000" },
            new() { Index = 1, Key = "2", Value = "Plain", ValueHex = "0200000000000000" },
        },
    };

    private static string Xml(params LiveFieldValue[] fields) =>
        CeXmlExportService.GenerateInstanceXml("\"Game.exe\"+1000", "MyObj", "UMyClass", fields);

    // ----- the helper -------------------------------------------------------------------------------------------

    [Theory]
    [InlineData("Key\u0001X", "Key\\u0001X")]
    [InlineData("Key\u0000X", "Key\\u0000X")]
    [InlineData("Key\u001FX", "Key\\u001FX")]
    [InlineData("Key￾X", "Key\\uFFFEX")]
    [InlineData("Key￿X", "Key\\uFFFFX")]
    public void Each_forbidden_character_becomes_its_code(string input, string expected)
        => Assert.Equal(expected, CeTextSafety.MakeXmlSafe(input));

    // A theory argument travels as UTF-8, where half a surrogate pair turns into U+FFFD: these take the code unit.
    [Theory]
    [InlineData(0xD800)]
    [InlineData(0xDBFF)]
    [InlineData(0xDC00)]
    [InlineData(0xDFFF)]
    public void A_lone_surrogate_becomes_its_code(int unit)
    {
        string code = "\\u" + unit.ToString("X4");
        Assert.Equal("Key" + code + "X", CeTextSafety.MakeXmlSafe("Key" + (char)unit + "X"));
        Assert.Equal(code, CeTextSafety.MakeXmlSafe(((char)unit).ToString()));
        Assert.Equal("X" + code, CeTextSafety.MakeXmlSafe("X" + (char)unit));
    }

    [Fact]
    public void A_pair_in_the_wrong_order_is_two_lone_halves()
        => Assert.Equal("A\\uDC00\\uD800B", CeTextSafety.MakeXmlSafe("A\uDC00\uD800B"));

    [Fact]
    public void A_pair_beside_a_lone_half_keeps_the_pair()
        => Assert.Equal("\U0001F600\\uD800", CeTextSafety.MakeXmlSafe("\U0001F600\uD800"));

    [Theory]
    [InlineData("plain text")]
    [InlineData("tab\there, line\nbreak, carriage\rreturn")]
    [InlineData("中文 與 日本語")]
    [InlineData("an emoji \U0001F600 is a surrogate PAIR")]
    [InlineData("� and ￼ are characters")]
    [InlineData("<&>\"' stay for the XML escape")]
    [InlineData("")]
    public void Text_XML_allows_comes_back_as_the_same_instance(string input)
        => Assert.Same(input, CeTextSafety.MakeXmlSafe(input));

    // ----- the CE XML export --------------------------------------------------------------------------------------

    [Theory]
    [InlineData(0, "Key\\u0007Bell")]
    [InlineData(1, "Key\\uFFFEEnd")]
    [InlineData(2, "Key\\uD800End")]
    [InlineData(3, "Key\\uDC00End")]
    public void A_map_key_with_a_forbidden_character_yields_a_table_that_parses(int which, string shown)
    {
        string key = new[] { Bell, NonChar, LoneHigh, LoneLow }[which];
        var doc = XDocument.Parse(Xml(MapWithKey(key)));
        Assert.Contains(doc.Descendants("Description").Select(d => d.Value), v => v.Contains(shown));
    }

    [Fact]
    public void A_forbidden_character_in_a_drop_down_entry_yields_a_table_that_parses()
    {
        var doc = XDocument.Parse(Xml(MapWithNameValue(Bell)));
        var body = doc.Descendants("DropDownList").First().Value;
        Assert.Contains("Key\\u0007Bell", body);
    }

    [Fact]
    public void The_hierarchical_emitter_parses_too()
    {
        var xml = CeXmlExportService.GenerateHierarchicalXml("\"Game.exe\"+1000", "MyObj",
            new List<UE5DumpUI.ViewModels.BreadcrumbItem>(), new[] { MapWithKey(LoneHigh) });
        Assert.NotNull(XDocument.Parse(xml).Root);
    }

    [Fact]
    public void A_step_name_in_the_GWorld_walk_script_s_comments_yields_a_table_that_parses()
    {
        var spine = new List<UE5DumpUI.ViewModels.BreadcrumbItem>
        {
            new() { Address = "0x1000", Label = "GWorld", FieldName = "GWorld" },
            new() { Address = "0x2000", Label = Bell, FieldName = Bell, FieldOffset = 0x30, IsPointerDeref = true },
        };
        var xml = CeXmlExportService.GenerateGWorldWalkedSymbolXml("S", spine, useAob: false,
            aob: "", aobPos: 0, aobLen: 0, gworldSlotAddr: "0x7FF600001000");
        var script = XDocument.Parse(xml).Descendants("AssemblerScript").First().Value;
        Assert.Contains("Key\\u0007Bell", script);
    }

    // ----- the other table writers ----------------------------------------------------------------------------------

    [Fact]
    public void The_cheat_table_builder_escape_yields_text_that_parses()
    {
        var doc = XDocument.Parse("<D>" + CheatTableBuilder.EscapeXml(Bell + LoneHigh + NonChar) + "</D>");
        Assert.Equal("Key\\u0007BellKey\\uD800EndKey\\uFFFEEnd", doc.Root!.Value);
    }

    [Fact]
    public void The_structure_dissect_escape_yields_text_that_parses()
    {
        var doc = XDocument.Parse("<D a=\"" + CsxExportService.EscapeXml(Bell + LoneLow) + "\"/>");
        Assert.Equal("Key\\u0007BellKey\\uDC00End", doc.Root!.Attribute("a")!.Value);
    }

    // ----- the push to the AOBMaker plugin ------------------------------------------------------------------------

    [Fact]
    public void Text_pushed_to_the_plugin_holds_no_forbidden_character()
    {
        // CE stores what the plugin hands it with its own escaping, which knows only the metacharacters; a saved table
        // then stops at the first forbidden character.
        var msg = new AobMakerMessage
        {
            Type = "CreateAAScript",
            Description = Bell,
            Group = NonChar,
            Name = LoneHigh,
            Script = "-- " + LoneLow,
            Address = Bell,
            Symbol = NonChar,
            Nodes = new List<AobMakerRecordNode> { new() { Id = 1, Desc = Bell, Addr = LoneHigh, Type = "4 Bytes" } },
        };
        var json = Encoding.UTF8.GetString(AobMakerBridgeService.EncodeMessage(msg));
        var back = JsonSerializer.Deserialize(json, AobMakerJsonContext.Default.AobMakerMessage)!;

        Assert.Equal("Key\\u0007Bell", back.Description);
        Assert.Equal("Key\\uFFFEEnd", back.Group);
        Assert.Equal("Key\\uD800End", back.Name);
        Assert.Equal("-- Key\\uDC00End", back.Script);
        Assert.Equal("Key\\u0007Bell", back.Address);
        Assert.Equal("Key\\uFFFEEnd", back.Symbol);
        Assert.Equal("Key\\u0007Bell", back.Nodes![0].Desc);
        Assert.Equal("Key\\uD800End", back.Nodes[0].Addr);
        // The caller's message is not rewritten behind its back.
        Assert.Equal(Bell, msg.Description);
    }

    [Fact]
    public void A_plain_message_is_encoded_as_before()
    {
        var msg = new AobMakerMessage { Type = "CreateAAScript", Description = "Bow & Arrow 中文", Script = "x = 1" };
        Assert.Equal(JsonSerializer.Serialize(msg, AobMakerJsonContext.Relaxed.AobMakerMessage),
                     Encoding.UTF8.GetString(AobMakerBridgeService.EncodeMessage(msg)));
    }

    // ----- Lua string literals ------------------------------------------------------------------------------------

    [Theory]
    [InlineData("a\u0001b", "a\\001b")]
    [InlineData("a\u001Fb", "a\\031b")]
    [InlineData("a\u0000b", "a\\000b")]
    [InlineData("a￾b", "a\\u{FFFE}b")]
    [InlineData("a￿b", "a\\u{FFFF}b")]
    public void A_lua_literal_carries_no_forbidden_character(string input, string expected)
        => Assert.Equal(expected, CeLuaHygiene.EscapeLuaString(input));

    [Theory]
    [InlineData(0xD800)]
    [InlineData(0xDC00)]
    public void A_lua_literal_spells_a_lone_surrogate_as_the_replacement_character(int unit)
    {
        Assert.Equal("a\\u{FFFD}b", CeLuaHygiene.EscapeLuaString("a" + (char)unit + "b"));
        Assert.Equal("a\\u{FFFD}", CeLuaHygiene.EscapeLuaString("a" + (char)unit));
    }

    [Fact]
    public void A_lua_literal_keeps_a_surrogate_pair()
        => Assert.Equal("x\U0001F600y", CeLuaHygiene.EscapeLuaString("x\U0001F600y"));

    [Fact]
    public void The_escapes_mean_the_same_bytes_to_CE_s_Lua()
    {
        // The literal must still be valid Lua 5.3 after the XML layer: '\001' and '\u{FFFE}' are; '\u0001' is not.
        string lit = CeLuaHygiene.EscapeLuaString("a\u0001b\u001F9c￾d");
        Assert.True(CeTextSafety.MakeXmlSafe(lit) == lit, lit);
        var (exit, output) = CeLua53Host.Run(
            "local s = '" + lit + "'\n" +
            "local want = 'a' .. string.char(1) .. 'b' .. string.char(31) .. '9c' .. string.char(0xEF, 0xBF, 0xBE) .. 'd'\n" +
            "print(s == want and 'SAME' or ('DIFF ' .. #s))\n");
        Assert.True(exit == 0, output);
        Assert.Contains("SAME", output);
    }
}
