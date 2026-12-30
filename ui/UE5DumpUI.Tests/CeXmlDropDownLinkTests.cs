using System;
using System.Collections.Generic;
using System.Linq;
using System.Xml.Linq;
using UE5DumpUI.Models;
using UE5DumpUI.Services;
using UE5DumpUI.ViewModels;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// [CEXML-DROPDOWN-SELF-LINK] 2026-12-22 The first record of an enum carries its drop-down list and later ones link to it
/// by Description. Cheat Engine looks the name up in a table it fills in record order, whatever the letters' case, and a
/// later record of the same name replaces the earlier (<c>TAddresslist.rebuildDescriptionCache</c>, its
/// <c>TStringHashList</c> made with <c>Create(false)</c>). A record under a list's name that holds no list therefore takes
/// every link to it, and shows a number itself.
/// </summary>
public class CeXmlDropDownLinkTests
{
    private static XDocument Export(IReadOnlyList<LiveFieldValue> fields,
        Dictionary<string, List<LiveFieldValue>>? structs = null, Dictionary<string, List<LiveFieldValue>>? targets = null,
        bool flattenStructs = false, bool flattenRecords = false, int pad = 0) =>
        XDocument.Parse(CeXmlExportService.GenerateInstanceXml("\"Game.exe\"+1000", "Obj", "UObj", fields,
            resolvedStructs: structs, resolvedInstances: targets,
            flattenLeafStructs: flattenStructs, flattenLeafRecords: flattenRecords, fabricateArrayCount: pad));

    /// <summary>The text with the marks of linked lists (<c>#4F1C</c>) left out, in one name or in a whole export.</summary>
    internal static string Unmarked(string text) =>
        System.Text.RegularExpressions.Regex.Replace(text, " #[0-9A-F]{4}(?=\"?<|$)", "");

    private static string Desc(XElement e) => ((string?)e.Element("Description") ?? "").Trim('"');

    private static List<XElement> Records(XDocument doc) => doc.Descendants("CheatEntry").ToList();

    /// <summary>The Descriptions Cheat Engine keeps out of its lookup, in any letter case, as they read as type names
    /// (<c>ForbiddenSearchDescriptions</c>): a link to one finds nothing.</summary>
    private static readonly HashSet<string> NotLookedUp = new(System.StringComparer.OrdinalIgnoreCase)
    {
        "BYTE", "WORD", "DWORD", "QWORD", "UINT64", "CHAR", "SHORT", "LONG", "LONGLONG", "INT64", "INT", "FLOAT",
        "DOUBLE", "DOUBLE32L", "DOUBLE32H",
    };

    /// <summary>The list Cheat Engine shows a record's value by: its own, or the one its link leads to; "" for none.</summary>
    private static Dictionary<XElement, string> Lists(XDocument doc)
    {
        var byName = new Dictionary<string, XElement>(System.StringComparer.OrdinalIgnoreCase);
        foreach (var e in Records(doc).Where(e => !NotLookedUp.Contains(Desc(e)))) byName[Desc(e)] = e;
        string Of(XElement e, int hops) =>
            (string?)e.Element("DropDownListLink") is not { } link ? (string?)e.Element("DropDownList") ?? ""
            : hops < 8 && byName.TryGetValue(link, out var to) ? Of(to, hops + 1) : "";
        return Records(doc).ToDictionary(e => e, e => Of(e, 0));
    }

    /// <summary>Every record at these offsets shows its value by a list that names it.</summary>
    private static void AssertNamed(XDocument doc, string name, int records, params string[] addresses)
    {
        var lists = Lists(doc);
        var rows = Records(doc).Where(e => addresses.Contains((string?)e.Element("Address"))).ToList();
        Assert.Equal(records, rows.Count);
        Assert.All(rows, e => Assert.Contains($":{name}", lists[e]));
    }

    private static LiveFieldValue Enum(string name, int offset, string addr = "0xE000", string value = "Busy") => new()
    {
        Name = name, TypeName = "EnumProperty", Offset = offset, Size = 1, EnumAddr = addr,
        EnumEntries = new() { new() { Value = 0, Name = "None" }, new() { Value = 1, Name = value } },
    };

    private static LiveFieldValue Leaf(string name, string type, int offset) => new() { Name = name, TypeName = type, Offset = offset, Size = 4 };

    /// <summary>An array of structs at 0x20, stride 0x100; every item has these fields.</summary>
    private static (LiveFieldValue Field, Dictionary<string, List<LiveFieldValue>> Structs) StructArray(int items, params LiveFieldValue[] body) => (new()
    {
        Name = "Items", TypeName = "ArrayProperty", ArrayInnerType = "StructProperty", ArrayStructType = "FItem", ArrayCount = items,
        ArrayElemSize = 0x100, Offset = 0x20, ArrayDataAddr = "0x100000", ArrayStructClassAddr = "0x500",
        ArrayElements = Enumerable.Range(0, items).Select(i => new ArrayElementValue
            { Index = i, StructFields = new() { new() { Name = "Any", TypeName = "IntProperty", Size = 4 } } }).ToList(),
    }, Enumerable.Range(0, items).ToDictionary(i => $"0x{0x100000 + i * 0x100:X}", _ => body.ToList()));

    /// <summary>Exports pasted one after another into one cheat table.</summary>
    private static XDocument Pasted(params XDocument[] exports) => new(new XElement("CheatTable",
        new XElement("CheatEntries", exports.SelectMany(d => d.Root!.Element("CheatEntries")!.Elements()))));

    [Fact]
    public void Two_exports_in_one_table_keep_their_own_lists()
    {
        // Two classes, each with a State of its own enum that a second field shares, and a third with a State that is a
        // number: whichever is pasted last must not answer the others' links.
        XDocument One(string enumAddr, string value, int at) => Export(new[] { Enum("State", at, enumAddr, value), Enum("Mode", at + 4, enumAddr, value) });
        var a = One("0xE000", "Busy", 0x30);
        var b = One("0xE100", "Asleep", 0x50);
        var plain = Export(new[] { Leaf("State", "IntProperty", 0x70) });
        foreach (var doc in new[] { Pasted(a, b, plain), Pasted(plain, b, a), Pasted(b, plain, a, a) })
        {
            AssertNamed(doc, "Busy", doc.Descendants("CheatEntry").Count(e => (string?)e.Element("Address") is "+30" or "+34"), "+30", "+34");
            AssertNamed(doc, "Asleep", 2, "+50", "+54");
        }
    }

    [Fact]
    public void A_list_is_given_the_mark_only_when_another_record_links_to_it()
    {
        // The mark is part of the name the user sees, so it is written where it does something.
        var doc = Export(new[] { Enum("State", 0x30), Enum("Mode", 0x34), Enum("Kind", 0x38, "0xE200", "Metal"), Leaf("Level", "IntProperty", 0x3C) });
        string At(string address) => Desc(Records(doc).Single(e => (string?)e.Element("Address") == address));
        Assert.Matches("^State #[0-9A-F]{4}$", At("+30"));
        Assert.Equal(new[] { "Mode", "Kind", "Level" }, new[] { At("+34"), At("+38"), At("+3C") });
        Assert.Equal(At("+30"), (string?)Records(doc).Single(e => (string?)e.Element("Address") == "+34").Element("DropDownListLink"));
        // The same export twice reads the same.
        Assert.Equal(doc.ToString(), Export(new[] { Enum("State", 0x30), Enum("Mode", 0x34), Enum("Kind", 0x38, "0xE200", "Metal"), Leaf("Level", "IntProperty", 0x3C) }).ToString());
    }

    [Fact]
    public void Every_item_of_an_array_of_structs_shows_the_enums_names()
    {
        var (items, structs) = StructArray(3, Enum("State", 0x77));
        var doc = Export(new[] { items, Enum("Mode", 0x930) }, structs);
        AssertNamed(doc, "Busy", 4, "+77", "+930");   // and so does a later field of the enum
        Assert.Equal(new[] { "State", "State.001", "State.002" },
            Records(doc).Where(e => (string?)e.Element("Address") == "+77").Select(e => Unmarked(Desc(e))));
    }

    [Fact]
    public void Every_item_of_an_array_of_objects_shows_them()
    {
        var items = new LiveFieldValue
        {
            Name = "Items", TypeName = "ArrayProperty", ArrayInnerType = "ObjectProperty", ArrayCount = 3, ArrayElemSize = 8,
            Offset = 0x20, ArrayDataAddr = "0x2000",
            ArrayElements = Enumerable.Range(0, 3).Select(i => new ArrayElementValue { Index = i, PtrAddress = $"0xA0{i}00", PtrClassName = "Item" }).ToList(),
        };
        AssertNamed(Export(new[] { items }, targets: items.ArrayElements!.ToDictionary(e => e.PtrAddress!, _ => new List<LiveFieldValue> { Enum("State", 0x77) })),
            "Busy", 3, "+77");
    }

    [Fact]
    public void An_enum_array_inside_each_item_shows_them()
    {
        var states = new LiveFieldValue
        {
            Name = "States", TypeName = "ArrayProperty", ArrayInnerType = "EnumProperty", ArrayEnumAddr = "0xE000", ArrayCount = 1,
            ArrayElemSize = 1, Offset = 0x77, ArrayDataAddr = "0x9000",
            ArrayEnumEntries = new() { new() { Value = 1, Name = "Busy" } },
            ArrayElements = new() { new() { Index = 0, Value = "1", RawIntValue = 1, EnumName = "Busy" } },
        };
        var (items, structs) = StructArray(3, states);
        var doc = Export(new[] { items }, structs);
        AssertNamed(doc, "Busy", 3, "+77");
        var lists = Lists(doc);
        var values = Records(doc).Where(e => (string?)e.Element("Address") == "+77").Select(g => g.Element("CheatEntries")!.Elements("CheatEntry").Single());
        Assert.All(values, e => Assert.Contains(":Busy", lists[e]));
    }

    [Theory]
    [InlineData("IntProperty")]       // a number
    [InlineData("StrProperty")]       // a string: its own read-only list would answer the links
    [InlineData("StructProperty")]    // a folder with fields in it
    [InlineData("ObjectProperty")]    // a pointer that is not opened
    [InlineData("other case")]
    [InlineData("empty folder")]
    public void Another_field_of_the_lists_name_does_not_take_its_links(string kind)
    {
        var second = kind switch
        {
            "other case" => Leaf("STATE", "IntProperty", 0x40),
            "StructProperty" => new() { Name = "State", TypeName = kind, Offset = 0x40, Size = 8, StructDataAddr = "0x7000", StructClassAddr = "0x501", StructTypeName = "FState" },
            "empty folder" => new() { Name = "State", TypeName = "StructProperty", Offset = 0x40, Size = 8, StructDataAddr = "0x7100", StructClassAddr = "0x501", StructTypeName = "FState" },
            "ObjectProperty" => new() { Name = "State", TypeName = kind, Offset = 0x40, Size = 8, PtrAddress = "0xF000", PtrClassName = "UState" },
            _ => Leaf("State", kind, 0x40),
        };
        var doc = Export(new[] { Enum("State", 0x30), second, Enum("Mode", 0x200) },
            new() { ["0x7000"] = new() { Leaf("Level", "IntProperty", 0) } });
        AssertNamed(doc, "Busy", 2, "+30", "+200");
        Assert.Equal(second.Name + ".001", Desc(Records(doc).Single(e => (string?)e.Element("Address") == "+40")));
    }

    [Fact]
    public void A_soft_pointer_arrays_own_list_does_not_take_them_either()
    {
        // Every item has a record named for the path's part, and each holds the paths' list: nothing links to those.
        var assets = new LiveFieldValue
        {
            Name = "Assets", TypeName = "ArrayProperty", Offset = 0x80, Size = 16, ArrayCount = 2, ArrayInnerType = "SoftObjectProperty",
            ArrayElemSize = 0x30, SoftArrayFNameSize = 8, SoftArrayIsTopLevelAssetPath = true,
            ArrayElements = new() { new() { Index = 0, Value = "/Game/A.A", RawIntValue = 7 }, new() { Index = 1, Value = "/Game/B.B", RawIntValue = 8 } },
        };
        AssertNamed(Export(new[] { Enum("PackageName", 0x38), assets, Enum("Mode", 0x200) }), "Busy", 2, "+38", "+200");
        Assert.Equal(new[] { "PackageName", "PackageName" },
            Records(Export(new[] { assets })).Where(e => (string?)e.Element("Address") == "+10").Select(Desc));
    }

    [Fact]
    public void A_list_is_not_kept_under_a_name_Cheat_Engine_does_not_look_up()
    {
        foreach (var name in NotLookedUp.Append("Short"))
            AssertNamed(Export(new[] { Enum(name, 0x30), Enum("Mode", 0x200) }), "Busy", 2, "+30", "+200");
        Assert.Equal("Float", Desc(Records(Export(new[] { Enum("State", 0x30), Leaf("Float", "FloatProperty", 0x40) }))[^1]));
    }

    [Fact]
    public void A_suffix_another_list_has_is_passed_over()
    {
        var doc = Export(new[] { Enum("State", 0x30), Enum("State.001", 0x34, "0xE100", "Red"), Leaf("State", "IntProperty", 0x40), Enum("Mode", 0x200), Enum("Hue", 0x210, "0xE100", "Red") });
        AssertNamed(doc, "Busy", 2, "+30", "+200");
        AssertNamed(doc, "Red", 2, "+34", "+210");
        Assert.Equal("State.002", Desc(Records(doc).Single(e => (string?)e.Element("Address") == "+40")));
    }

    [Theory]
    [InlineData(false)]
    [InlineData(true)]
    public void The_Live_Walkers_exports_do_the_same(bool aob)
    {
        var spine = new List<BreadcrumbItem> { new() { Address = "0x1000", Label = "GWorld", FieldName = "GWorld", IsPointerDeref = true } };
        var fields = new[] { Enum("State", 0x30), Leaf("STATE", "IntProperty", 0x40), Enum("Mode", 0x210) };
        XDocument Make() => XDocument.Parse(aob
            ? CeXmlExportService.GenerateAobWrappedXml("World", spine, fields, aob: "48 8B 1D ?? ?? ?? ??", aobPos: 3, aobLen: 7, moduleName: "Game.exe")
            : CeXmlExportService.GenerateHierarchicalXml("\"Game.exe\"+1000", "World", spine, fields));
        Make();
        var doc = Make();   // the second export starts over
        AssertNamed(doc, "Busy", 2, "+30", "+210");
        Assert.Equal("STATE.001", Desc(Records(doc).Single(e => (string?)e.Element("Address") == "+40")));
    }

    [Fact]
    public void Two_enums_of_one_name_in_another_case_keep_their_own_names()
    {
        var doc = Export(new[] { Enum("State", 0x30), Enum("STATE", 0x40, "0xE100", "Red"), Enum("Mode", 0x200), Enum("Hue", 0x210, "0xE100", "Red") });
        AssertNamed(doc, "Busy", 2, "+30", "+200");
        AssertNamed(doc, "Red", 2, "+40", "+210");
    }

    [Fact]
    public void Past_a_thousand_items_the_names_still_differ()
    {
        var (items, structs) = StructArray(1500, Enum("State", 0x77));
        var doc = Export(new[] { items }, structs);
        AssertNamed(doc, "Busy", 1500, "+77");
        var names = Records(doc).Where(e => (string?)e.Element("Address") == "+77").Select(Desc).ToList();
        Assert.Equal(names.Count, names.Distinct(System.StringComparer.OrdinalIgnoreCase).Count());
        Assert.Equal("State.1499", names[^1]);
    }

    [Fact]
    public void A_name_no_list_has_is_left_alone()
    {
        var (items, structs) = StructArray(3, Leaf("Level", "IntProperty", 0x77), Enum("State", 0x78));
        var doc = Export(new[] { items }, structs);
        Assert.Equal(new[] { "Level", "Level", "Level" }, Records(doc).Where(e => (string?)e.Element("Address") == "+77").Select(Desc));
        Assert.Single(Records(doc), e => Desc(e) == "Items");
    }

    /// <summary>At Drill Depth 0 no item is re-walked: its fields are the walk's own preview.</summary>
    [Theory]
    [InlineData(0)]
    [InlineData(4)]   // two padded rows, laid out as the items are
    public void The_items_of_an_array_that_is_not_opened_show_them_too(int pad)
    {
        var names = new List<EnumEntryValue> { new() { Value = 0, Name = "None" }, new() { Value = 1, Name = "Busy" } };
        var items = new LiveFieldValue
        {
            Name = "Items", TypeName = "ArrayProperty", ArrayInnerType = "StructProperty", ArrayStructType = "FItem", ArrayCount = 2,
            ArrayElemSize = 0x10, Offset = 0x20, ArrayDataAddr = "0x100000",
            ArrayElements = Enumerable.Range(0, 2).Select(i => new ArrayElementValue
            {
                Index = i,
                StructFields = new()
                {
                    new() { Name = "Level", TypeName = "IntProperty", Size = 4 },
                    new() { Name = "State", TypeName = "EnumProperty", Offset = 4, Size = 1, EnumAddr = "0xE000", EnumEntries = names },
                    new() { Name = "Next", TypeName = "ByteProperty", Offset = 5, Size = 1, EnumAddr = "0xE000", EnumEntries = names },
                    new() { Name = "Kind", TypeName = "EnumProperty", Offset = 6, Size = 1, EnumAddr = "0xE100" },
                },
            }).ToList(),
        };
        var doc = Export(new[] { items, Enum("Mode", 0x930) }, pad: pad);

        AssertNamed(doc, "Busy", Math.Max(2, pad) * 2 + 1, "+4", "+5", "+930");
        // One list for the items and what follows them; the padded rows keep one of their own.
        Assert.Equal(pad == 0 ? 1 : 2, Records(doc).Count(e => e.Element("DropDownList") != null));
        Assert.All(Records(doc).Where(e => (string?)e.Element("Address") == "+6"), e => Assert.Equal("", Lists(doc)[e]));
    }

    [Fact]
    public void A_second_export_starts_over()
    {
        var (items, structs) = StructArray(2, Enum("State", 0x77));
        Export(new[] { items }, structs);
        Assert.Equal(new[] { "State", "State.001" },
            Records(Export(new[] { items }, structs)).Where(e => (string?)e.Element("Address") == "+77").Select(e => Unmarked(Desc(e))));
    }

    // ----- [CEXML-FLATTEN-ENUM-NAMES] A flattened struct ----------------------------------------------------------------

    [Theory]
    [InlineData(true)]
    [InlineData(false)]
    public void A_flattened_structs_enum_shows_its_names(bool primitiveOnly)
    {
        var stats = new LiveFieldValue { Name = "Stats", TypeName = "StructProperty", Offset = 0x40, Size = 8, StructDataAddr = "0x7000", StructClassAddr = "0x501", StructTypeName = "FStats" };
        var doc = Export(new[] { stats, Enum("Mode", 0x200) },
            new() { ["0x7000"] = new() { Leaf("Level", "IntProperty", 0), Enum("State", 4) } },
            flattenStructs: primitiveOnly, flattenRecords: !primitiveOnly);
        Assert.Equal(new[] { "UObj: Obj", "Stats ▸ Level", "Stats ▸ State", "Mode" }, Records(doc).Select(e => Unmarked(Desc(e))));
        AssertNamed(doc, "Busy", 2, "+44", "+200");
    }

    [Fact]
    public void So_does_every_flattened_item_of_a_map()
    {
        var map = new LiveFieldValue
        {
            Name = "Stock", TypeName = "MapProperty", Offset = 0x50, Size = 80, MapCount = 2, MapKeyType = "IntProperty", MapKeySize = 4,
            MapValueType = "StructProperty", MapValueStructAddr = "0x501", MapValueStructType = "FStats", MapValueSize = 8, MapValueOffset = 8,
            MapStride = 0x18, MapDataAddr = "0x9000",
            MapElements = new() { new() { Index = 0, Key = "5" }, new() { Index = 1, Key = "6" } },
        };
        var body = new List<LiveFieldValue> { Leaf("Level", "IntProperty", 0), Enum("State", 4) };
        var doc = Export(new[] { map }, new() { ["0x9008"] = body, ["0x9020"] = body }, flattenRecords: true, pad: 4);
        AssertNamed(doc, "Busy", 4, "+C", "+24", "+3C", "+54");   // the two items and the two padded slots
    }

    // ---- [CEXML-ENUM-VALUE-WIDTH] the values in a list: Cheat Engine compares their TEXT with the record's, which is
    // unsigned and of the field's width ----

    private static List<EnumEntryValue> Entries(params (long Value, string Name)[] entries) =>
        entries.Select(e => new EnumEntryValue { Value = e.Value, Name = e.Name }).ToList();

    private static LiveFieldValue Sized(string name, int offset, int size, List<EnumEntryValue> entries,
        string type = "EnumProperty") => new()
    {
        Name = name, TypeName = type, Offset = offset, Size = size, EnumAddr = "0xE000", EnumName = "None",
        EnumEntries = entries,
    };

    private static LiveFieldValue SizedArray(string name, int offset, int size, List<EnumEntryValue>? entries,
        params ArrayElementValue[] elements) => new()
    {
        Name = name, TypeName = "ArrayProperty", Offset = offset, Size = 16, ArrayInnerType = "EnumProperty",
        ArrayCount = elements.Length, ArrayElemSize = size, ArrayDataAddr = "0xD000",
        ArrayEnumAddr = entries == null ? "" : "0xE000", ArrayEnumEntries = entries, ArrayElements = elements.ToList(),
    };

    /// <summary>The lines of the list the record at this address shows its value by.</summary>
    private static string[] ListAt(XDocument doc, string address) =>
        Lists(doc).Single(l => (string?)l.Key.Element("Address") == address).Value
            .Split('\n', System.StringSplitOptions.RemoveEmptyEntries | System.StringSplitOptions.TrimEntries);

    [Theory]
    [InlineData("ByteProperty", 1, "255:None", "254:Low")]
    [InlineData("EnumProperty", 1, "255:None", "254:Low")]
    [InlineData("EnumProperty", 2, "65535:None", "65534:Low")]
    [InlineData("EnumProperty", 4, "4294967295:None", "4294967294:Low")]
    [InlineData("EnumProperty", 8, "18446744073709551615:None", "18446744073709551614:Low")]
    public void A_negative_enumerator_is_listed_as_the_record_shows_it(string type, int size, string none, string low)
    {
        var doc = Export(new[] { Sized("State", 0x10, size, Entries((-1, "None"), (-2, "Low"), (0, "Idle")), type) });

        Assert.Equal(new[] { none, low, "0:Idle" }, ListAt(doc, "+10"));
    }

    [Fact]
    public void An_enumerator_the_field_cannot_hold_is_not_listed()
    {
        var entries = Entries((0, "Idle"), (255, "Last"), (256, "E_MAX"), (-128, "Low"), (-129, "Lower"));

        Assert.Equal(new[] { "0:Idle", "255:Last", "128:Low" },
            ListAt(Export(new[] { Sized("State", 0x10, 1, entries) }), "+10"));
        Assert.Equal(new[] { "0:Idle", "255:Last", "128:Low" },
            ListAt(Export(new[] { SizedArray("States", 0x20, 1, entries, new ArrayElementValue { Index = 0 }) }), "+0"));
    }

    [Fact]
    public void An_enum_with_no_value_the_field_can_hold_gets_no_list()
    {
        var entries = Entries((256, "A"), (300, "B"));
        var doc = Export(new[]
        {
            Sized("State", 0x10, 1, entries), Sized("Again", 0x11, 1, entries),
            SizedArray("States", 0x20, 1, entries, new ArrayElementValue { Index = 0 }),
        });

        Assert.Empty(doc.Descendants("DropDownList"));
        Assert.Empty(doc.Descendants("DropDownListLink"));
        Assert.Contains(Records(doc), e => (string?)e.Element("Address") == "+10");
        Assert.Contains(Records(doc), e => (string?)e.Element("Address") == "+0");
    }

    [Fact]
    public void Records_of_one_enum_share_a_list_only_at_the_same_width()
    {
        // TEnumAsByte holds in one byte what an enum class : int32 holds in four, and an array has its own width.
        var entries = Entries((-1, "None"), (0, "Idle"), (256, "Far"));
        var doc = Export(new[]
        {
            Sized("Small", 0x10, 1, entries, "ByteProperty"), Sized("Wide", 0x14, 4, entries),
            Sized("Small2", 0x18, 1, entries), Sized("Wide2", 0x1C, 4, entries),
            SizedArray("States", 0x20, 4, entries, new ArrayElementValue { Index = 0 }),
        });

        string[] small = { "255:None", "0:Idle" }, wide = { "4294967295:None", "0:Idle", "256:Far" };
        Assert.Equal(small, ListAt(doc, "+10"));
        Assert.Equal(small, ListAt(doc, "+18"));
        Assert.Equal(wide, ListAt(doc, "+14"));
        Assert.Equal(wide, ListAt(doc, "+1C"));
        Assert.Equal(wide, ListAt(doc, "+0"));
        Assert.Equal(2, doc.Descendants("DropDownList").Count());
    }

    [Fact]
    public void A_list_made_of_the_elements_themselves_has_the_values_the_records_show()
    {
        var doc = Export(new[]
        {
            SizedArray("States", 0x20, 4, null,
                new ArrayElementValue { Index = 0, RawIntValue = -1, EnumName = "None" },
                new ArrayElementValue { Index = 1, RawIntValue = 3, EnumName = "Busy" }),
        });

        Assert.Equal(new[] { "4294967295:None", "3:Busy" }, ListAt(doc, "+4"));
    }

    [Fact]
    public void A_map_s_list_has_the_values_the_records_show()
    {
        var doc = Export(new[]
        {
            new LiveFieldValue
            {
                Name = "Kinds", TypeName = "MapProperty", Offset = 0x30, Size = 80, MapCount = 1,
                MapKeyType = "IntProperty", MapKeySize = 4, MapValueType = "EnumProperty", MapValueSize = 8,
                MapDataAddr = "0xD000",
                MapElements = new() { new() { Index = 0, Key = "7", Value = "None", ValueHex = "FFFFFFFFFFFFFFFF" } },
            },
        });

        Assert.Equal("18446744073709551615:None", ((string?)doc.Descendants("DropDownList").Single())!.Trim());
    }
}
