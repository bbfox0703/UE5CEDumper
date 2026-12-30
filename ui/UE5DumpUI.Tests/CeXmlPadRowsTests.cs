using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using System.Xml.Linq;
using UE5DumpUI.Models;
using UE5DumpUI.Services;
using UE5DumpUI.ViewModels;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// [CEXML-PAD-ROWS] 2026-12-22 Copy CE Field pads a selected container with rows for items a later save will hold.
/// <para>The row count is the Fabricate count, or, by the live count, twice the smallest power of two that holds the
/// items, never past 512. Every item that was read keeps its row whatever the count says.</para>
/// <para>A TMap / TSet is a TSparseArray: a removed item leaves a free slot, and Add takes a free slot before it grows
/// the array, so a missing index is as much a future item as one past the end. Both get a row.</para>
/// </summary>
public class CeXmlPadRowsTests
{
    private static XDocument Export(LiveFieldValue field, int pad = 0, bool byLive = false,
        Dictionary<string, List<LiveFieldValue>>? structs = null,
        Dictionary<string, List<LiveFieldValue>>? instances = null,
        bool dedup = false, bool flattenLeaf = false, bool find = false, int skip = 8) =>
        XDocument.Parse(CeXmlExportService.GenerateInstanceXml("\"Game.exe\"+1000", "Obj", "UObj", new[] { field },
            resolvedStructs: structs, resolvedInstances: instances, dedupShared: dedup, flattenLeafStructs: flattenLeaf,
            fabricateArrayCount: pad, fabricateByLiveCount: byLive, ceFindEntries: find, ceFindSkipFlatUpTo: skip));

    private static string Desc(XElement e) => ((string?)e.Element("Description") ?? "").Trim('"');

    private static XElement Entry(XDocument doc, string desc) =>
        doc.Descendants("CheatEntry").Single(e => CeXmlDropDownLinkTests.Unmarked(Desc(e)) == desc);

    private static List<XElement> Rows(XElement group) =>
        group.Element("CheatEntries")!.Elements("CheatEntry").ToList();

    private static List<XElement> Rows(XDocument doc, string group) => Rows(Entry(doc, group));

    /// <summary>The slot numbers of a group's rows, in the order they are written.</summary>
    private static List<int> Slots(XDocument doc, string group) =>
        Rows(doc, group).Select(e => int.Parse(Desc(e)[1..Desc(e).IndexOf(']')])).ToList();

    private static XElement Slot(XDocument doc, string group, int slot) =>
        Rows(doc, group).Single(e => Desc(e).StartsWith($"[{slot}]", System.StringComparison.Ordinal));

    private static LiveFieldValue Int(string name, int offset) =>
        new() { Name = name, TypeName = "IntProperty", Offset = offset, Size = 4 };

    private static LiveFieldValue Array(string inner, int elemSize, int walked, int? count = null) => new()
    {
        Name = "Items", TypeName = "ArrayProperty", ArrayInnerType = inner,
        ArrayCount = count ?? walked, ArrayElemSize = elemSize, Offset = 0x20, ArrayDataAddr = "0x2000",
        ArrayElements = Enumerable.Range(0, walked).Select(i => new ArrayElementValue { Index = i, Value = $"{i}" }).ToList(),
    };

    private static LiveFieldValue ObjectArray(int walked) => new()
    {
        Name = "Items", TypeName = "ArrayProperty", ArrayInnerType = "ObjectProperty",
        ArrayCount = walked, ArrayElemSize = 8, Offset = 0x20, ArrayDataAddr = "0x2000",
        ArrayElements = Enumerable.Range(0, walked).Select(i => new ArrayElementValue
            { Index = i, PtrAddress = $"0x{0xA0000 + i * 0x100:X}", PtrClassName = "Item" }).ToList(),
    };

    private static Dictionary<string, List<LiveFieldValue>> Targets(LiveFieldValue objectArray) =>
        objectArray.ArrayElements!.ToDictionary(e => e.PtrAddress!, _ => new List<LiveFieldValue> { Int("Level", 0x58), Int("Exp", 0x5C) });

    private static LiveFieldValue StructArray(int walked) => new()
    {
        Name = "Items", TypeName = "ArrayProperty", ArrayInnerType = "StructProperty", ArrayStructType = "FItem",
        ArrayCount = walked, ArrayElemSize = 0x20, Offset = 0x20, ArrayDataAddr = "0x2000", ArrayStructClassAddr = "0x500",
        ArrayElements = Enumerable.Range(0, walked).Select(i => new ArrayElementValue
            { Index = i, StructFields = new() { new() { Name = "Amount", TypeName = "IntProperty", Offset = 0, Size = 4 } } }).ToList(),
    };

    /// <summary>A TMap with these slots in use. Stride 0x18, the value at +8, the data at 0x9000.</summary>
    private static LiveFieldValue Map(string valueType, int valueSize, params int[] slots) => new()
    {
        Name = "Stock", TypeName = "MapProperty", Offset = 0x50, Size = 80,
        MapCount = slots.Length, MapKeyType = "IntProperty", MapValueType = valueType,
        MapKeySize = 4, MapValueSize = valueSize, MapValueOffset = 8, MapStride = 0x18, MapDataAddr = "0x9000",
        MapValueStructAddr = valueType == "StructProperty" ? "0x600" : "",
        MapValueStructType = valueType == "StructProperty" ? "FStock" : "",
        MapElements = slots.Select(i => new ContainerElementValue
        {
            Index = i, Key = $"key{i}", Value = $"Name{i}", ValueHex = $"{i + 1:X2}000000",
            ValuePtrAddress = valueType == "ObjectProperty" ? $"0x{0xB0000 + i * 0x100:X}" : "",
            ValuePtrClassName = valueType == "ObjectProperty" ? "Item" : "",
        }).ToList(),
    };

    private static LiveFieldValue Set(string elemType, int elemSize, params int[] slots) => new()
    {
        Name = "Seen", TypeName = "SetProperty", Offset = 0xA0, Size = 80,
        SetCount = slots.Length, SetElemType = elemType, SetElemSize = elemSize, SetStride = 0x18, SetDataAddr = "0x9000",
        SetElemStructAddr = elemType == "StructProperty" ? "0x700" : "",
        SetElemStructType = elemType == "StructProperty" ? "FSeen" : "",
        SetElements = slots.Select(i => new ContainerElementValue
        {
            Index = i, Key = $"key{i}",
            KeyPtrAddress = elemType == "ObjectProperty" ? $"0x{0xC0000 + i * 0x100:X}" : "",
            KeyPtrName = elemType == "ObjectProperty" ? $"Item_{i}" : "",
            KeyPtrClassName = elemType == "ObjectProperty" ? "Item" : "",
        }).ToList(),
    };

    // ----- the count ------------------------------------------------------------------------------------------------

    [Theory]
    [InlineData(0, 2)]
    [InlineData(1, 2)]
    [InlineData(2, 4)]
    [InlineData(3, 8)]
    [InlineData(4, 8)]
    [InlineData(16, 32)]
    [InlineData(17, 64)]
    [InlineData(46, 128)]
    [InlineData(255, 512)]
    [InlineData(256, 512)]
    [InlineData(257, 512)]
    [InlineData(100_000, 512)]
    [InlineData(int.MaxValue, 512)]
    public void The_live_count_pads_to_twice_the_power_of_two_that_holds_it_at_most_512(int items, int rows) =>
        Assert.Equal(rows, CeXmlExportService.RowsForLiveCount(items));

    [Fact]
    public void By_the_live_count_an_array_pads_whatever_the_fixed_count_says()
    {
        foreach (int pad in new[] { 0, 4, 4096 })
            Assert.Equal(Enumerable.Range(0, 16), Slots(Export(Array("IntProperty", 4, 5), pad, byLive: true), "Items"));
    }

    [Fact]
    public void The_live_count_is_Num_not_the_items_Array_Limit_let_through()
    {
        // 46 items of which 10 were read: 128 rows, not the 32 that 10 items would give.
        var doc = Export(Array("IntProperty", 4, 10, count: 46), byLive: true);
        Assert.Equal(Enumerable.Range(0, 128), Slots(doc, "Items"));
    }

    [Fact]
    public void By_the_live_count_every_padded_kind_of_array_pads()
    {
        Assert.Equal(Enumerable.Range(0, 8), Slots(Export(Array("StrProperty", 16, 3), byLive: true), "Items"));

        var objects = ObjectArray(3);
        var doc = Export(objects, byLive: true, instances: Targets(objects));
        Assert.Equal(Enumerable.Range(0, 8), Slots(doc, "Items"));
        Assert.All(Rows(doc, "Items"), r => Assert.Equal(new[] { "Level", "Exp" }, Rows(r).Select(Desc)));

        var structs = new Dictionary<string, List<LiveFieldValue>>();
        for (int i = 0; i < 3; i++) structs[$"0x{0x2000 + i * 0x20:X}"] = new() { Int("Amount", 0), Int("Kind", 4) };
        doc = Export(StructArray(3), byLive: true, structs: structs);
        Assert.Equal(Enumerable.Range(0, 8), Slots(doc, "Items"));
        Assert.All(Rows(doc, "Items"), r => Assert.Equal(new[] { "Amount", "Kind" }, Rows(r).Select(Desc)));
    }

    [Fact]
    public void Every_item_that_was_read_keeps_its_row_past_the_cap()
    {
        Assert.Equal(Enumerable.Range(0, 600), Slots(Export(Array("IntProperty", 4, 600), byLive: true), "Items"));

        // The fixed count's own ceiling is 4096 rows, and Array Limit reads up to 16384.
        var objects = ObjectArray(4100);
        Assert.Equal(4100, Rows(Export(objects, pad: 4, instances: Targets(objects)), "Items").Count);
        Assert.Equal(4100, Rows(Export(objects, byLive: true, instances: Targets(objects)), "Items").Count);
    }

    [Fact]
    public void Off_pads_nothing()
    {
        Assert.Equal(new[] { 0, 1, 2 }, Slots(Export(Array("IntProperty", 4, 3)), "Items"));
        Assert.Equal(new[] { 0, 3 }, Slots(Export(Map("IntProperty", 4, 0, 3)), "Stock"));
        Assert.Equal(new[] { 0, 3 }, Slots(Export(Set("IntProperty", 4, 0, 3)), "Seen"));
    }

    // ----- TMap / TSet ----------------------------------------------------------------------------------------------

    [Fact]
    public void A_map_gets_a_row_for_each_free_slot_and_past_its_last_in_slot_order()
    {
        var doc = Export(Map("IntProperty", 4, 0, 1, 3), pad: 6);
        Assert.Equal(Enumerable.Range(0, 6), Slots(doc, "Stock"));
        foreach (int free in new[] { 2, 4, 5 })
        {
            var row = Slot(doc, "Stock", free);
            Assert.Equal($"[{free}]", Desc(row));   // no key: the slot holds none yet
            Assert.Equal($"+{free * 0x18:X}", (string?)row.Element("Address"));
            Assert.Equal(new[] { ("Key", "+0", "4 Bytes"), ("Value", "+8", "4 Bytes") },
                Rows(row).Select(r => (Desc(r), (string)r.Element("Address")!, (string)r.Element("VariableType")!)));
        }
        Assert.Equal("[3] key3", Desc(Slot(doc, "Stock", 3)));   // an item keeps the name it had
    }

    [Fact]
    public void By_the_live_count_a_map_counts_its_slots_up_to_the_last_in_use()
    {
        // Two items, but the second sits in slot 5: six slots are in use or free, so 8 hold them and 16 rows are written.
        Assert.Equal(Enumerable.Range(0, 16), Slots(Export(Map("IntProperty", 4, 0, 5), byLive: true), "Stock"));
        Assert.Equal(Enumerable.Range(0, 16), Slots(Export(Set("IntProperty", 4, 0, 5), byLive: true), "Seen"));
    }

    [Fact]
    public void By_the_live_count_a_map_Array_Limit_cut_pads_from_its_whole_count()
    {
        var read = Map("IntProperty", 4, 0, 1, 2);
        var cut = new LiveFieldValue
        {
            Name = "Stock", TypeName = "MapProperty", Offset = 0x50, Size = 80, MapCount = 46,
            MapKeyType = read.MapKeyType, MapValueType = read.MapValueType, MapKeySize = 4, MapValueSize = 4,
            MapValueOffset = 8, MapStride = 0x18, MapDataAddr = "0x9000", MapElements = read.MapElements,
        };
        Assert.Equal(128, Rows(Export(cut, byLive: true), "Stock").Count);
    }

    [Fact]
    public void A_far_slot_keeps_its_row_without_a_row_for_every_slot_before_it()
    {
        Assert.Equal(new[] { 0, 1, 2, 3, 900 }, Slots(Export(Map("IntProperty", 4, 0, 900), pad: 4), "Stock"));
        Assert.Equal(Enumerable.Range(0, 512).Append(900), Slots(Export(Map("IntProperty", 4, 0, 900), byLive: true), "Stock"));
        Assert.Equal(new[] { 0, 1, 2, 3, 900 }, Slots(Export(Set("IntProperty", 4, 0, 900), pad: 4), "Seen"));
    }

    [Fact]
    public void A_padded_map_slot_of_an_object_opens_like_an_item_and_is_never_called_shared()
    {
        var map = Map("ObjectProperty", 8, 0, 2);
        var targets = map.MapElements!.ToDictionary(e => e.ValuePtrAddress,
            _ => new List<LiveFieldValue> { Int("Level", 0x58), Int("Exp", 0x5C) });
        var doc = Export(map, pad: 4, instances: targets, dedup: true);
        Assert.Equal(Enumerable.Range(0, 4), Slots(doc, "Stock"));
        foreach (int slot in Enumerable.Range(0, 4))
        {
            var value = Rows(Slot(doc, "Stock", slot)).Single(r => Desc(r) == "Value");
            Assert.Equal("+8", (string?)value.Element("Address"));
            Assert.Equal("0", (string?)value.Element("Offsets")!.Element("Offset"));
            Assert.Equal(new[] { ("Level", "+58"), ("Exp", "+5C") },
                Rows(value).Select(r => (Desc(r), (string)r.Element("Address")!)));
        }
        Assert.DoesNotContain("(shared)", doc.ToString());
        Assert.DoesNotContain("fab:", doc.ToString());
    }

    // [CEXML-SET-OBJECT-FLAT] A set's object pointers open as an array's and a map's do.

    private static List<LiveFieldValue> LevelAndExp() => new() { Int("Level", 0x58), Int("Exp", 0x5C) };

    private static void OpensAt(XElement row, string address)
    {
        Assert.Equal(address, (string?)row.Element("Address"));
        Assert.Equal("0", (string?)row.Element("Offsets")!.Element("Offset"));
        Assert.Equal(new[] { ("Level", "+58"), ("Exp", "+5C") },
            Rows(row).Select(r => (Desc(r), (string)r.Element("Address")!)));
    }

    private static void IsFlatPointer(XElement row)
    {
        Assert.Null(row.Element("CheatEntries"));
        Assert.Equal("8 Bytes", (string?)row.Element("VariableType"));
    }

    [Fact]
    public void A_set_of_objects_opens_each_item_that_was_resolved_and_keeps_the_rest_flat()
    {
        var set = Set("ObjectProperty", 8, 0, 2, 3);
        set.SetElements![2] = new ContainerElementValue { Index = 3, Key = "none" };   // a null pointer
        var doc = Export(set, instances: new() { ["0xC0000"] = LevelAndExp() });
        Assert.Equal(new[] { 0, 2, 3 }, Slots(doc, "Seen"));
        OpensAt(Slot(doc, "Seen", 0), "+0");
        IsFlatPointer(Slot(doc, "Seen", 2));
        IsFlatPointer(Slot(doc, "Seen", 3));
    }

    [Fact]
    public void A_padded_set_slot_of_an_object_opens_like_an_item_and_is_never_called_shared()
    {
        var doc = Export(Set("ObjectProperty", 8, 0, 2), pad: 4, dedup: true,
            instances: new() { ["0xC0000"] = LevelAndExp(), ["0xC0200"] = LevelAndExp() });
        foreach (int slot in Enumerable.Range(0, 4)) OpensAt(Slot(doc, "Seen", slot), $"+{slot * 0x18:X}");
        Assert.DoesNotContain("(shared)", doc.ToString());
        Assert.DoesNotContain("fab:", doc.ToString());

        foreach (int slot in Enumerable.Range(0, 4))   // no item was resolved: no layout to give
            IsFlatPointer(Slot(Export(Set("ObjectProperty", 8, 0, 2), pad: 4), "Seen", slot));
    }

    [Fact]
    public void A_set_does_not_open_an_asset_the_export_leaves_out()
    {
        var set = Set("ObjectProperty", 8, 0, 1);
        set.SetElements![0] = new ContainerElementValue
            { Index = 0, KeyPtrAddress = "0xC0000", KeyPtrName = "Icon", KeyPtrClassName = "Texture2D" };
        var targets = new Dictionary<string, List<LiveFieldValue>>
            { ["0xC0000"] = new() { Int("SizeX", 0), Int("SizeY", 4) }, ["0xC0100"] = LevelAndExp() };
        XDocument Doc(bool exclude) => XDocument.Parse(CeXmlExportService.GenerateInstanceXml("\"Game.exe\"+1000", "Obj", "UObj",
            new[] { set }, resolvedInstances: targets, excludeSystemComponents: exclude, fabricateArrayCount: 3));
        Assert.Contains("SizeX", Doc(exclude: false).ToString());
        var doc = Doc(exclude: true);
        Assert.DoesNotContain("SizeX", doc.ToString());
        IsFlatPointer(Slot(doc, "Seen", 0));
        OpensAt(Slot(doc, "Seen", 1), "+18");
        OpensAt(Slot(doc, "Seen", 2), "+30");   // the layout comes from the item the export shows
    }

    [Fact]
    public void A_set_whose_items_open_always_gets_a_Find_entry_and_a_flat_one_follows_the_row_rule()
    {
        bool Finds(XDocument doc) => Rows(doc, "Seen").Any(r => Desc(r) == CeFindScriptGenerator.Description);
        var set = Set("ObjectProperty", 8, 0, 1);
        Assert.True(Finds(Export(set, find: true, instances: new() { ["0xC0000"] = LevelAndExp() })));
        Assert.False(Finds(Export(set, find: true)));
        Assert.True(Finds(Export(set, find: true, skip: 1)));
    }

    [Fact]
    public void Two_maps_padded_in_one_export_do_not_share_their_padded_slots()
    {
        // The dedup set lives for the whole export, so a padded slot needs a key of its own per map. A map's offset is
        // relative to the struct that holds it, so two structs of one type put their maps at the same one.
        LiveFieldValue At(string name, int offset, string data)
        {
            var m = Map("ObjectProperty", 8, 0);
            return new LiveFieldValue
            {
                Name = name, TypeName = "MapProperty", Offset = offset, Size = 80, MapCount = 1,
                MapKeyType = m.MapKeyType, MapValueType = m.MapValueType, MapKeySize = 4, MapValueSize = 8,
                MapValueOffset = 8, MapStride = 0x18, MapDataAddr = data,
                MapElements = new() { new() { Index = 0, Key = "k", ValuePtrAddress = "0x" + name, ValuePtrClassName = "Item" } },
            };
        }
        LiveFieldValue Bag(string name, int offset, string at) =>
            new() { Name = name, TypeName = "StructProperty", Offset = offset, StructDataAddr = at, StructTypeName = "FBag" };
        var fields = new[] { Bag("First", 0x100, "0x7000"), Bag("Second", 0x200, "0x7100") };
        var structs = new Dictionary<string, List<LiveFieldValue>>
        {
            ["0x7000"] = new() { At("AA", 0x50, "0x9000") },
            ["0x7100"] = new() { At("BB", 0x50, "0xA000") },
        };
        var targets = new Dictionary<string, List<LiveFieldValue>>
        {
            ["0xAA"] = new() { Int("Level", 0x58), Int("Exp", 0x5C) },
            ["0xBB"] = new() { Int("Level", 0x58), Int("Exp", 0x5C) },
        };
        var xml = CeXmlExportService.GenerateInstanceXml("\"Game.exe\"+1000", "Obj", "UObj", fields,
            resolvedStructs: structs, resolvedInstances: targets, dedupShared: true, fabricateArrayCount: 3);
        Assert.DoesNotContain("(shared)", xml);
        Assert.Equal(6, XDocument.Parse(xml).Descendants("CheatEntry").Count(e => Desc(e) == "Level"));
    }

    [Fact]
    public void A_padded_map_slot_does_not_open_an_asset_the_export_leaves_out()
    {
        // Values 0 and 1 are engine assets, which "exclude system components" keeps out of the items' rows.
        var map = Map("ObjectProperty", 8, 0, 1);
        var assets = new LiveFieldValue
        {
            Name = "Stock", TypeName = "MapProperty", Offset = 0x50, Size = 80, MapCount = 2,
            MapKeyType = map.MapKeyType, MapValueType = map.MapValueType, MapKeySize = 4, MapValueSize = 8,
            MapValueOffset = 8, MapStride = 0x18, MapDataAddr = "0x9000",
            MapElements = map.MapElements!.Select(e => new ContainerElementValue
                { Index = e.Index, Key = e.Key, ValuePtrAddress = e.ValuePtrAddress, ValuePtrClassName = "Texture2D" }).ToList(),
        };
        var targets = map.MapElements!.ToDictionary(e => e.ValuePtrAddress, _ => new List<LiveFieldValue> { Int("SizeX", 0x58), Int("SizeY", 0x5C) });
        string Xml(bool exclude) => CeXmlExportService.GenerateInstanceXml("\"Game.exe\"+1000", "Obj", "UObj", new[] { assets },
            resolvedInstances: targets, excludeSystemComponents: exclude, fabricateArrayCount: 4);
        Assert.DoesNotContain("SizeX", Xml(exclude: true));
        Assert.Equal(4, XDocument.Parse(Xml(exclude: false)).Descendants("CheatEntry").Count(e => Desc(e) == "SizeX"));
    }

    [Theory]
    [InlineData(false)]
    [InlineData(true)]
    public void A_padded_map_slot_of_a_struct_is_laid_out_like_an_item(bool flatten)
    {
        var map = Map("StructProperty", 8, 0, 2);
        var structs = new Dictionary<string, List<LiveFieldValue>>
        {
            ["0x9008"] = new() { Int("Amount", 0), Int("Kind", 4) },
            ["0x9038"] = new() { Int("Amount", 0), Int("Kind", 4) },
        };
        var doc = Export(map, pad: 4, structs: structs, flattenLeaf: flatten);
        if (flatten)
        {
            // Each slot is three rows: its key and its value's two fields, at the slot's own offset.
            Assert.Equal(new[] { 0, 0, 0, 1, 1, 1, 2, 2, 2, 3, 3, 3 }, Slots(doc, "Stock"));
            Assert.Equal(new[] { ("[3] ▸ Key", "+48"), ("[3] ▸ Amount", "+50"), ("[3] ▸ Kind", "+54") },
                Rows(doc, "Stock").Where(r => Desc(r).StartsWith("[3]", System.StringComparison.Ordinal))
                    .Select(r => (Desc(r), (string)r.Element("Address")!)));
        }
        else
        {
            Assert.Equal(Enumerable.Range(0, 4), Slots(doc, "Stock"));
            foreach (int slot in new[] { 1, 3 })
            {
                var value = Rows(Slot(doc, "Stock", slot)).Single(r => Desc(r) == "Value");
                Assert.Equal("+8", (string?)value.Element("Address"));
                Assert.Equal(new[] { "Amount", "Kind" }, Rows(value).Select(Desc));
            }
        }
    }

    [Fact]
    public void A_padded_map_slot_names_its_value_from_the_same_drop_down()
    {
        var doc = Export(Map("NameProperty", 8, 0, 1), pad: 3);
        var link = (string?)Rows(Slot(doc, "Stock", 0)).Single(r => Desc(r) == "Value").Element("DropDownListLink");
        Assert.Equal("Stock", CeXmlDropDownLinkTests.Unmarked(link!));
        Assert.Equal(link, doc.Descendants("CheatEntry").Where(e => e.Element("DropDownList") != null).Select(Desc).First());
        Assert.Equal(link, (string?)Rows(Slot(doc, "Stock", 2)).Single(r => Desc(r) == "Value").Element("DropDownListLink"));
    }

    [Fact]
    public void A_set_pads_its_free_slots_and_its_tail()
    {
        var doc = Export(Set("IntProperty", 4, 0, 2), pad: 4);
        Assert.Equal(new[] { ("[0] key0", "+0"), ("[1]", "+18"), ("[2] key2", "+30"), ("[3]", "+48") },
            Rows(doc, "Seen").Select(r => (Desc(r), (string)r.Element("Address")!)));
        Assert.All(Rows(doc, "Seen"), r => Assert.Equal("4 Bytes", (string?)r.Element("VariableType")));

        doc = Export(Set("StrProperty", 16, 0, 2), pad: 4);
        Assert.Equal(Enumerable.Range(0, 4), Slots(doc, "Seen"));
        Assert.All(Rows(doc, "Seen"), r => Assert.Equal("String", (string?)r.Element("VariableType")));

        var structs = new Dictionary<string, List<LiveFieldValue>>
        {
            ["0x9000"] = new() { Int("Amount", 0), Int("Kind", 4) },
            ["0x9030"] = new() { Int("Amount", 0), Int("Kind", 4) },
        };
        doc = Export(Set("StructProperty", 8, 0, 2), pad: 4, structs: structs);
        Assert.Equal(Enumerable.Range(0, 4), Slots(doc, "Seen"));
        Assert.Equal("+48", (string?)Slot(doc, "Seen", 3).Element("Address"));
        Assert.All(Rows(doc, "Seen"), r => Assert.Equal(new[] { "Amount", "Kind" }, Rows(r).Select(Desc)));
    }

    [Fact]
    public void Padded_set_rows_count_toward_the_Find_skip()
    {
        static bool HasFind(XDocument doc) =>
            Rows(doc, "Seen").Any(r => Desc(r) == CeFindScriptGenerator.Description);
        Assert.False(HasFind(Export(Set("IntProperty", 4, 0, 2), pad: 8, find: true, skip: 8)));
        Assert.True(HasFind(Export(Set("IntProperty", 4, 0, 2), pad: 9, find: true, skip: 8)));
        Assert.True(HasFind(Export(Set("IntProperty", 4, 0, 1, 2, 3, 4), byLive: true, find: true, skip: 8)));
    }

    // ----- a padded row and the objects its layout points at -------------------------------------------------------

    /// <summary>A row with everything under it, as text without the record IDs.</summary>
    private static string Shape(XElement row)
    {
        var copy = new XElement(row);
        copy.DescendantsAndSelf("ID").Remove();
        return copy.ToString();
    }

    private static LiveFieldValue Ptr(string name, int offset, string to) =>
        new() { Name = name, TypeName = "ObjectProperty", Offset = offset, Size = 8, PtrAddress = to, PtrClassName = "Item" };

    [Theory]
    [InlineData("map of structs")]
    [InlineData("map of objects")]
    [InlineData("set of structs")]
    [InlineData("object array")]
    public void An_item_reads_the_same_whether_a_padded_row_stands_before_it_or_not(string kind)
    {
        // Slot 0 is free (or null), so its padded row is written before the items'. An object is written in full once
        // per export, and that has to be under the item that points at it.
        var part = new List<LiveFieldValue> { Int("Level", 0x58), Int("Exp", 0x5C) };
        var structs = new Dictionary<string, List<LiveFieldValue>>();
        var instances = new Dictionary<string, List<LiveFieldValue>> { ["0xAAA"] = part, ["0xBBB"] = part };
        LiveFieldValue field;
        switch (kind)
        {
            case "map of structs":
                field = Map("StructProperty", 0x10, 1, 2);
                structs["0x9020"] = new() { Ptr("Item", 0, "0xAAA"), Int("Count", 8) };
                structs["0x9038"] = new() { Ptr("Item", 0, "0xBBB"), Int("Count", 8) };
                break;
            case "set of structs":
                field = Set("StructProperty", 0x10, 1, 2);
                structs["0x9018"] = new() { Ptr("Item", 0, "0xAAA"), Int("Count", 8) };
                structs["0x9030"] = new() { Ptr("Item", 0, "0xBBB"), Int("Count", 8) };
                break;
            case "map of objects":
                field = Map("ObjectProperty", 8, 1, 2);
                // The part points back at its owner: expanded under a padded row, the item itself would read as shared.
                instances["0xAAA"] = new() { Int("Level", 0x58), Ptr("Owner", 0x60, "0xB0100") };
                instances["0xB0100"] = new() { Ptr("Part", 0x30, "0xAAA"), Int("Count", 8) };
                instances["0xB0200"] = new() { Ptr("Part", 0x30, "0xBBB"), Int("Count", 8) };
                break;
            default:
                field = ObjectArray(3);
                field.ArrayElements![0] = new ArrayElementValue { Index = 0, PtrAddress = "0x0" };
                instances["0xA0100"] = new() { Ptr("Part", 0x30, "0xAAA"), Int("Count", 8) };
                instances["0xA0200"] = new() { Ptr("Part", 0x30, "0xBBB"), Int("Count", 8) };
                break;
        }
        var plain = Export(field, structs: structs, instances: instances, dedup: true);
        var padded = Export(field, pad: 4, structs: structs, instances: instances, dedup: true);
        Assert.Equal(Enumerable.Range(0, 4), Slots(padded, field.Name));
        foreach (int slot in new[] { 1, 2 })
        {
            Assert.Contains("\"Level\"", Shape(Slot(plain, field.Name, slot)));
            Assert.Equal(Shape(Slot(plain, field.Name, slot)), Shape(Slot(padded, field.Name, slot)));
        }
        // The padded rows, before the items and after them, name the pointer and say why it is not opened. It is not
        // "shared": what a later save puts there is an object of its own.
        foreach (int slot in new[] { 0, 3 })
        {
            var row = Shape(Slot(padded, field.Name, slot));
            Assert.Contains("(padded row, not opened)", row);
            Assert.DoesNotContain("(shared)", row);
            Assert.DoesNotContain("Level", row);
            Assert.Contains("Count", row);
        }
        // Without the shared-object rule nothing is written once only, so a padded row opens like an item.
        var open = Export(field, pad: 4, structs: structs, instances: instances);
        foreach (int slot in new[] { 0, 3 })
            Assert.Contains("Level", Shape(Slot(open, field.Name, slot)));
    }

    [Theory]
    [InlineData("object array")]
    [InlineData("struct array")]
    [InlineData("map")]
    [InlineData("set")]
    public void A_container_inside_a_padded_row_does_not_take_an_items_objects_either(string kind)
    {
        // The row holds a container and then a pointer: neither what the container points at nor the pointer after it
        // may count as written before the item itself is.
        LiveFieldValue Nested(string at, string to) => kind switch
        {
            "object array" => new()
            {
                Name = "Inner", TypeName = "ArrayProperty", ArrayInnerType = "ObjectProperty", ArrayCount = 1, ArrayElemSize = 8,
                Offset = 0x10, ArrayDataAddr = at, ArrayElements = new() { new() { Index = 0, PtrAddress = to, PtrClassName = "Item" } },
            },
            "struct array" => new()
            {
                Name = "Inner", TypeName = "ArrayProperty", ArrayInnerType = "StructProperty", ArrayStructType = "FIn", ArrayCount = 1,
                ArrayElemSize = 8, Offset = 0x10, ArrayDataAddr = at, ArrayStructClassAddr = "0x500",
                ArrayElements = new() { new() { Index = 0, StructFields = new() { new() { Name = "To", TypeName = "ObjectProperty", Offset = 0, Size = 8 } } } },
            },
            "map" => new()
            {
                Name = "Inner", TypeName = "MapProperty", Offset = 0x10, Size = 80, MapCount = 1, MapKeyType = "IntProperty",
                MapValueType = "ObjectProperty", MapKeySize = 4, MapValueSize = 8, MapValueOffset = 8, MapStride = 0x18, MapDataAddr = at,
                MapElements = new() { new() { Index = 0, Key = "k", ValuePtrAddress = to, ValuePtrClassName = "Item" } },
            },
            _ => new()
            {
                Name = "Inner", TypeName = "SetProperty", Offset = 0x10, Size = 80, SetCount = 1, SetElemType = "StructProperty",
                SetElemSize = 8, SetStride = 0x10, SetDataAddr = at, SetElemStructAddr = "0x500", SetElemStructType = "FIn",
                SetElements = new() { new() { Index = 0, Key = "k" } },
            },
        };
        var part = new List<LiveFieldValue> { Int("Level", 0x58), Int("Exp", 0x5C) };
        var structs = new Dictionary<string, List<LiveFieldValue>>
        {
            ["0x9020"] = new() { Nested("0xE000", "0xAAA"), Ptr("Item", 0x60, "0xBBB") },
            ["0xE000"] = new() { Ptr("To", 0, "0xAAA") },
        };
        var instances = new Dictionary<string, List<LiveFieldValue>> { ["0xAAA"] = part, ["0xBBB"] = part };
        var map = Map("StructProperty", 0x68, 1);
        var plain = Shape(Slot(Export(map, structs: structs, instances: instances, dedup: true), "Stock", 1));
        var padded = Export(map, pad: 3, structs: structs, instances: instances, dedup: true);
        Assert.Equal(2, plain.Split("\"Level\"").Length - 1);
        Assert.Equal(plain, Shape(Slot(padded, "Stock", 1)));
        foreach (int slot in new[] { 0, 2 })
            Assert.Equal(2, Shape(Slot(padded, "Stock", slot)).Split("(padded row, not opened)").Length - 1);
    }

    [Fact]
    public void A_padded_row_takes_the_layout_of_the_first_item_that_has_one()
    {
        // A null first value is common, so the first item is not always the one to copy.
        var map = Map("ObjectProperty", 8, 0, 1, 2);
        map.MapElements![0] = new ContainerElementValue { Index = 0, Key = "none" };
        var body = new List<LiveFieldValue> { Int("Level", 0x58), Int("Exp", 0x5C) };
        var doc = Export(map, pad: 4, instances: new() { ["0xB0200"] = body });
        Assert.Contains("Level", Shape(Slot(doc, "Stock", 3)));

        doc = Export(Map("StructProperty", 8, 0, 1), pad: 3, structs: new() { ["0x9020"] = body });
        Assert.Contains("Level", Shape(Slot(doc, "Stock", 2)));

        doc = Export(StructArray(2), pad: 3, structs: new() { ["0x2020"] = body });
        Assert.Contains("Level", Shape(Slot(doc, "Items", 2)));

        // An asset the export leaves out is passed over for an item it shows.
        map.MapElements[1] = new ContainerElementValue { Index = 1, Key = "icon", ValuePtrAddress = "0xCC", ValuePtrClassName = "Texture2D" };
        var xml = CeXmlExportService.GenerateInstanceXml("\"Game.exe\"+1000", "Obj", "UObj", new[] { map },
            resolvedInstances: new() { ["0xCC"] = new() { Int("SizeX", 0), Int("SizeY", 4) }, ["0xB0200"] = body },
            excludeSystemComponents: true, fabricateArrayCount: 4);
        Assert.Contains("Level", Shape(Slot(XDocument.Parse(xml), "Stock", 3)));
        Assert.DoesNotContain("SizeX", xml);
    }

    [Theory]
    [InlineData("WeakObjectProperty", false)]
    [InlineData("SoftObjectProperty", false)]
    [InlineData("InterfaceProperty", true)]
    public void Only_a_padded_value_that_holds_an_address_is_dereferenced(string type, bool opens)
    {
        // A weak pointer holds an index and a serial number: following it as an address reads nonsense.
        var map = Map(type, 16, 0);
        map.MapElements![0] = new ContainerElementValue { Index = 0, Key = "k", ValuePtrAddress = "0xB0000", ValuePtrClassName = "Item" };
        var doc = Export(map, pad: 2, instances: new() { ["0xB0000"] = new() { Int("Level", 0x58), Int("Exp", 0x5C) } });
        foreach (int slot in new[] { 0, 1 })
        {
            var value = Rows(Slot(doc, "Stock", slot)).Single(r => Desc(r) == "Value");
            Assert.Equal(opens, value.Element("Offsets") is not null);
            Assert.Equal(opens, value.Element("CheatEntries") is not null);
        }
    }

    // ----- a padded row and the items' drop-down lists --------------------------------------------------------------

    private static readonly List<EnumEntryValue> States = new() { new() { Value = 0, Name = "Bag" }, new() { Value = 1, Name = "Worn" } };

    /// <summary>An item's drop-down field, by the ways the export has to name a value.</summary>
    private static LiveFieldValue Named(string kind) => kind switch
    {
        "enum" => new() { Name = "State", TypeName = "EnumProperty", Offset = 0, Size = 1, EnumAddr = "0xE0", EnumEntries = States },
        "enum array" => new()
        {
            Name = "State", TypeName = "ArrayProperty", ArrayInnerType = "EnumProperty", ArrayCount = 1, ArrayElemSize = 1, Offset = 0,
            ArrayDataAddr = "0xD000", ArrayEnumAddr = "0xE0", ArrayEnumEntries = States, ArrayElements = new() { new() { Index = 0, RawIntValue = 1 } },
        },
        "enum array without its enum" => new()
        {
            Name = "State", TypeName = "ArrayProperty", ArrayInnerType = "EnumProperty", ArrayCount = 1, ArrayElemSize = 1, Offset = 0,
            ArrayDataAddr = "0xD000", ArrayElements = new() { new() { Index = 0, RawIntValue = 1, EnumName = "Worn" } },
        },
        "name array" => new()
        {
            Name = "State", TypeName = "ArrayProperty", ArrayInnerType = "NameProperty", ArrayCount = 1, ArrayElemSize = 8, Offset = 0,
            ArrayDataAddr = "0xD000", ArrayElements = new() { new() { Index = 0, RawIntValue = 7, Value = "Worn" } },
        },
        _ => new()
        {
            Name = "State", TypeName = "MapProperty", Offset = 0, Size = 80, MapCount = 1, MapKeyType = "IntProperty", MapValueType = "NameProperty",
            MapKeySize = 4, MapValueSize = 8, MapValueOffset = 8, MapStride = 0x18, MapDataAddr = "0xD000",
            MapElements = new() { new() { Index = 0, Key = "k", Value = "Worn", ValueHex = "07000000" } },
        },
    };

    [Theory]
    [InlineData("enum", "map")]
    [InlineData("enum", "objects")]
    [InlineData("enum array", "map")]
    [InlineData("enum array", "objects")]
    [InlineData("enum array without its enum", "map")]
    [InlineData("name array", "map")]
    [InlineData("name array", "objects")]
    [InlineData("map of names", "map")]
    public void A_padded_row_keeps_its_drop_down_lists_apart_from_the_items(string kind, string container)
    {
        // Cheat Engine finds a linked list by the record's description, and of two records with one description it keeps
        // the later. A padded row with an item's description, before or after it, would take the item's list away.
        LiveFieldValue field;
        var structs = new Dictionary<string, List<LiveFieldValue>>();
        var instances = new Dictionary<string, List<LiveFieldValue>>();
        var body = new List<LiveFieldValue> { Named(kind), Int("Count", 0x58) };
        if (container == "map")
        {
            field = Map("StructProperty", 0x60, 1);
            structs["0x9020"] = body;
        }
        else
        {
            field = ObjectArray(2);
            field.ArrayElements![0] = new ArrayElementValue { Index = 0, PtrAddress = "0x0" };
            instances["0xA0100"] = body;
        }
        // A field after the container, of the same enum: its record links to the item's list.
        var after = new LiveFieldValue { Name = "Best", TypeName = "EnumProperty", Offset = 0x200, Size = 1, EnumAddr = "0xE0", EnumEntries = States };
        XDocument Make(int pad) => XDocument.Parse(CeXmlExportService.GenerateInstanceXml("\"Game.exe\"+1000", "Obj", "UObj",
            new[] { field, after }, resolvedStructs: structs, resolvedInstances: instances, fabricateArrayCount: pad));
        var plain = Make(0);
        var padded = Make(4);
        Assert.Equal(Enumerable.Range(0, 4), Slots(padded, field.Name));
        Assert.Contains("Worn", Shape(Slot(plain, field.Name, 1)));
        Assert.Equal(Shape(Slot(plain, field.Name, 1)), Shape(Slot(padded, field.Name, 1)));
        Assert.Equal(Shape(Entry(plain, "Best")), Shape(Entry(padded, "Best")));

        var last = new Dictionary<string, XElement>();
        foreach (var e in padded.Descendants("CheatEntry")) last[Desc(e)] = e;
        var real = Slot(padded, field.Name, 1).DescendantsAndSelf("CheatEntry").Append(Entry(padded, "Best")).ToHashSet();
        foreach (var e in padded.Descendants("CheatEntry").Where(e => e.Element("DropDownListLink") is not null))
        {
            var target = last[(string)e.Element("DropDownListLink")!];
            Assert.NotNull(target.Element("DropDownList"));
            Assert.Equal(real.Contains(e), real.Contains(target));
        }
        // A padded row still names its values, once an item is there.
        foreach (int slot in new[] { 0, 2, 3 })
            Assert.Contains(Slot(padded, field.Name, slot).Descendants("CheatEntry"),
                e => e.Element("DropDownList") is not null || e.Element("DropDownListLink") is not null);
    }

    [Fact]
    public void However_many_padded_rows_come_first_an_item_keeps_its_own_name_for_its_list()
    {
        var map = Map("StructProperty", 0x60, 1500);
        var structs = new Dictionary<string, List<LiveFieldValue>>
            { [$"0x{0x9000 + 1500 * 0x18 + 8:X}"] = new() { Named("name array"), Int("Count", 0x58) } };
        var plain = Shape(Slot(Export(map, structs: structs), "Stock", 1500));
        var padded = Export(map, pad: 2048, structs: structs);
        Assert.Equal(plain, Shape(Slot(padded, "Stock", 1500)));
        var owners = padded.Descendants("CheatEntry").Where(e => e.Element("DropDownList") is not null).Select(Desc).ToList();
        Assert.Equal(2048, owners.Count);
        Assert.Equal(owners.Count, owners.Distinct().Count());
    }

    [Fact]
    public void An_item_the_export_does_not_open_is_not_given_another_items_layout()
    {
        // A class in an object array is a type, not data, and a walk can fail: such an item is a flat pointer. Another
        // item's fields laid over it would be wrong, and writing one would write into it.
        var field = ObjectArray(3);
        field.ArrayElements![1] = new ArrayElementValue { Index = 1, PtrAddress = "0xC1A55", PtrClassName = "BlueprintGeneratedClass" };
        field.ArrayElements[2] = new ArrayElementValue { Index = 2, PtrAddress = "0x0" };
        var instances = new Dictionary<string, List<LiveFieldValue>> { ["0xA0000"] = new() { Int("Level", 0x58), Int("Exp", 0x5C) } };
        var plain = Shape(Slot(Export(field, instances: instances), "Items", 1));
        var padded = Export(field, pad: 4, instances: instances);
        Assert.DoesNotContain("Level", plain);
        Assert.Equal(plain, Shape(Slot(padded, "Items", 1)));
        foreach (int slot in new[] { 0, 2, 3 })
            Assert.Contains("Level", Shape(Slot(padded, "Items", slot)));
    }

    [Theory]
    [InlineData("map of structs")]
    [InlineData("map of objects")]
    [InlineData("set of structs")]
    [InlineData("set of objects")]
    [InlineData("object array")]
    [InlineData("struct array")]
    public void Padded_rows_leave_room_for_the_items_and_the_fields_after_them(string kind)
    {
        // The size guard stops an export that outgrows it. What it cuts must be padding before it is anything read.
        const int guard = 60_000;
        var body = Enumerable.Range(0, 16).Select(i => Int($"Field{i}", i * 4)).ToList();
        var structs = new Dictionary<string, List<LiveFieldValue>>
        {
            [$"0x{0x9000 + 40 * 0x18 + 8:X}"] = body, [$"0x{0x9000 + 41 * 0x18 + 8:X}"] = body,
            [$"0x{0x9000 + 40 * 0x18:X}"] = body, [$"0x{0x9000 + 41 * 0x18:X}"] = body,
            ["0x2000"] = body, ["0x2020"] = body,
        };
        var instances = new Dictionary<string, List<LiveFieldValue>> { ["0xB2800"] = body, ["0xB2900"] = body, ["0xA2800"] = body, ["0xA2900"] = body,
            ["0xC2800"] = body, ["0xC2900"] = body };
        var field = kind switch
        {
            "map of structs" => Map("StructProperty", 0x10, 40, 41),
            "map of objects" => Map("ObjectProperty", 8, 40, 41),
            "set of structs" => Set("StructProperty", 0x10, 40, 41),
            "set of objects" => Set("ObjectProperty", 8, 40, 41),
            "object array" => ObjectArray(42),
            _ => StructArray(2),
        };
        if (kind == "object array")
            for (int i = 0; i < 40; i++) field.ArrayElements![i] = new ArrayElementValue { Index = i, PtrAddress = "0x0" };
        int[] items = kind == "struct array" ? new[] { 0, 1 } : new[] { 40, 41 };

        using var scope = CeXmlExportService.OverrideEmitCharBudgetForTest(guard);
        string Make(int pad) => CeXmlExportService.GenerateInstanceXml("\"Game.exe\"+1000", "Obj", "UObj",
            new[] { field, Int("After", 0x300) }, resolvedStructs: structs, resolvedInstances: instances, fabricateArrayCount: pad);
        var plain = XDocument.Parse(Make(0));
        Assert.False(CeXmlExportService.LastExportTruncated);
        Assert.False(CeXmlExportService.LastExportLeftOutPads);
        var padded = XDocument.Parse(Make(64));
        Assert.False(CeXmlExportService.LastExportTruncated);   // nothing that was read is missing
        Assert.True(CeXmlExportService.LastExportLeftOutPads);
        foreach (int slot in items)
            Assert.Equal(Shape(Slot(plain, field.Name, slot)), Shape(Slot(padded, field.Name, slot)));
        Assert.Single(padded.Descendants("CheatEntry"), e => Desc(e) == "After");
        Assert.True(Rows(padded, field.Name).Count > (kind == "object array" ? 0 : items.Length));
    }

    [Theory]
    [InlineData("IntProperty")]
    [InlineData("StrProperty")]
    [InlineData("SoftObjectProperty")]
    [InlineData("AssetObjectProperty")]
    [InlineData("StructProperty")]
    public void Padded_rows_of_a_plain_list_leave_room_for_the_fields_after_them_too(string inner)
    {
        // A soft-pointer row repeats the array's whole drop-down list, so its padded rows are the largest of all.
        var field = new LiveFieldValue
        {
            Name = "Items", TypeName = "ArrayProperty", ArrayInnerType = inner, ArrayCount = 2, ArrayElemSize = 0x20,
            Offset = 0x20, ArrayDataAddr = "0x2000", SoftArrayFNameSize = 8, SoftArrayPathOffset = 8,
            ArrayElements = new() { new() { Index = 0, Value = "/Game/A", RawIntValue = 5 }, new() { Index = 1, Value = "/Game/B", RawIntValue = 6 } },
        };
        using var scope = CeXmlExportService.OverrideEmitCharBudgetForTest(60_000);
        string Padded() => CeXmlExportService.GenerateInstanceXml("\"Game.exe\"+1000", "Obj", "UObj",
            new[] { field, Int("After", 0x300) }, fabricateArrayCount: 4096);
        var doc = XDocument.Parse(Padded());
        Assert.False(CeXmlExportService.LastExportTruncated);
        Assert.True(CeXmlExportService.LastExportLeftOutPads);
        Assert.InRange(Rows(doc, "Items").Count, 3, 4095);
        Assert.Single(doc.Descendants("CheatEntry"), e => Desc(e) == "After");
        // The next export starts clean, whichever kind it is.
        var spine = new List<BreadcrumbItem> { new() { Address = "0x1000", Label = "GWorld", FieldName = "GWorld", IsPointerDeref = true } };
        foreach (var next in new System.Action[]
        {
            () => CeXmlExportService.GenerateInstanceXml("\"Game.exe\"+1000", "Obj", "UObj", new[] { field }),
            () => CeXmlExportService.GenerateHierarchicalXml("\"Game.exe\"+1000", "GWorld", spine, new[] { field }),
            () => CeXmlExportService.GenerateAobWrappedXml("GWorld", spine, new[] { field }, "48 8B 05 ?? ?? ?? ??", 3, 7, "Game.exe"),
        })
        {
            Padded();
            Assert.True(CeXmlExportService.LastExportLeftOutPads);
            next();
            Assert.False(CeXmlExportService.LastExportLeftOutPads);
        }
    }

    // ----- every kind of TArray pads ------------------------------------------------------------------------------

    [Fact]
    public void A_struct_array_pads_at_Drill_Depth_0_from_the_fields_its_items_show()
    {
        // Drill Depth 0, the default, resolves no item struct: an item's rows come from the walk's own sub-fields.
        var doc = Export(StructArray(2), pad: 4);
        Assert.Equal(Enumerable.Range(0, 4), Slots(doc, "Items"));
        Assert.Equal("+60", (string?)Slot(doc, "Items", 3).Element("Address"));
        Assert.All(Rows(doc, "Items"), r => Assert.Equal(new[] { "Amount" }, Rows(r).Select(Desc)));

        // A struct whose fields the walk could not list: an empty group per item, for the user to fill in.
        var bare = new LiveFieldValue
        {
            Name = "Items", TypeName = "ArrayProperty", ArrayInnerType = "StructProperty", ArrayStructType = "FItem",
            ArrayCount = 2, ArrayElemSize = 0x20, Offset = 0x20, ArrayDataAddr = "0x2000",
            ArrayElements = new() { new() { Index = 0 }, new() { Index = 1 } },
        };
        doc = Export(bare, pad: 4);
        Assert.Equal(Enumerable.Range(0, 4), Slots(doc, "Items"));
        Assert.Equal("+60", (string?)Slot(doc, "Items", 3).Element("Address"));
    }

    [Theory]
    [InlineData("SoftObjectProperty")]
    [InlineData("AssetObjectProperty")]
    public void A_soft_pointer_array_pads(string inner)
    {
        var field = new LiveFieldValue
        {
            Name = "Items", TypeName = "ArrayProperty", ArrayInnerType = inner, ArrayCount = 2, ArrayElemSize = 0x20,
            Offset = 0x20, ArrayDataAddr = "0x2000", SoftArrayFNameSize = 8, SoftArrayPathOffset = 8,
            SoftArrayIsTopLevelAssetPath = true,
            ArrayElements = new() { new() { Index = 0, Value = "/Game/A", RawIntValue = 5 }, new() { Index = 1, Value = "/Game/B", RawIntValue = 6 } },
        };
        var doc = Export(field, byLive: true);
        Assert.Equal(Enumerable.Range(0, 4), Slots(doc, "Items"));
        Assert.Equal("[3]", Desc(Slot(doc, "Items", 3)));
        Assert.Equal("+60", (string?)Slot(doc, "Items", 3).Element("Address"));
        Assert.Equal(Rows(Slot(doc, "Items", 0)).Select(r => (Desc(r), (string)r.Element("Address")!)),
            Rows(Slot(doc, "Items", 3)).Select(r => (Desc(r), (string)r.Element("Address")!)));
    }

    [Fact]
    public void Padded_rows_carry_on_the_alternating_colours()
    {
        var body = new List<LiveFieldValue> { Int("Amount", 0), Int("Kind", 4) };
        foreach (var (field, structs) in new[]
        {
            (StructArray(1), new Dictionary<string, List<LiveFieldValue>> { ["0x2000"] = body }),
            (Map("StructProperty", 8, 0), new Dictionary<string, List<LiveFieldValue>> { ["0x9008"] = body }),
        })
        {
            var doc = XDocument.Parse(CeXmlExportService.GenerateInstanceXml("\"Game.exe\"+1000", "Obj", "UObj", new[] { field },
                resolvedStructs: structs, flattenLeafStructs: true, altColorEnabled: true,
                altRowColorEvenRgb: "112233", altRowColorOddRgb: "445566", fabricateArrayCount: 4));
            var colours = Rows(doc, field.Name).GroupBy(r => Desc(r)[..3])
                .Select(g => (string?)g.Select(r => (string?)r.Element("Color")).Distinct().Single()).ToList();
            Assert.Equal(4, colours.Count);
            Assert.NotNull(colours[0]);
            Assert.NotNull(colours[1]);
            Assert.NotEqual(colours[0], colours[1]);
            Assert.Equal(colours[0], colours[2]);
            Assert.Equal(colours[1], colours[3]);
        }
    }

    [Fact]
    public void A_table_rooted_at_an_AOB_symbol_pads_by_the_live_count_too()
    {
        var spine = new List<BreadcrumbItem> { new() { Address = "0x1000", Label = "GWorld", FieldName = "GWorld", IsPointerDeref = true } };
        string Xml(bool byLive) => CeXmlExportService.GenerateAobWrappedXml("GWorld", spine, new[] { Array("IntProperty", 4, 3) },
            "48 8B 05 ?? ?? ?? ??", 3, 7, "Game.exe", fabricateByLiveCount: byLive);
        Assert.Equal(Enumerable.Range(0, 8), Slots(XDocument.Parse(Xml(true)), "Items"));
        Assert.Equal(Enumerable.Range(0, 3), Slots(XDocument.Parse(Xml(false)), "Items"));
    }

    // ----- only the selected container pads -------------------------------------------------------------------------

    private static LiveFieldValue Inner(string kind) => kind switch
    {
        "array" => new LiveFieldValue
        {
            Name = "Inner", TypeName = "ArrayProperty", ArrayInnerType = "IntProperty", ArrayCount = 1, ArrayElemSize = 4,
            Offset = 0x8, ArrayElements = new() { new() { Index = 0, Value = "1" } },
        },
        _ => new LiveFieldValue
        {
            Name = "Inner", TypeName = "MapProperty", Offset = 0x8, Size = 80, MapCount = 1, MapKeyType = "IntProperty",
            MapValueType = "IntProperty", MapKeySize = 4, MapValueSize = 4, MapValueOffset = 4, MapStride = 0x10,
            MapDataAddr = "0xF000", MapElements = new() { new() { Index = 0, Key = "k", Value = "1" } },
        },
    };

    [Theory]
    [InlineData("array")]
    [InlineData("map")]
    public void A_container_inside_an_item_keeps_its_own_rows(string kind)
    {
        // Padding every level multiplies: 512 rows of 512 rows each.
        void OneRowEach(XDocument doc)
        {
            var inner = doc.Descendants("CheatEntry").Where(e => Desc(e) == "Inner").ToList();
            Assert.Equal(4, inner.Count);
            Assert.All(inner, e => Assert.Single(Rows(e)));
        }
        var body = new List<LiveFieldValue> { Int("Amount", 0), Inner(kind) };
        OneRowEach(Export(StructArray(1), pad: 4, structs: new() { ["0x2000"] = body }));
        OneRowEach(Export(Map("StructProperty", 0x58, 0), pad: 4, structs: new() { ["0x9008"] = body }));
        OneRowEach(Export(Set("StructProperty", 0x58, 0), pad: 4, structs: new() { ["0x9000"] = body }));
        OneRowEach(Export(ObjectArray(1), pad: 4, instances: new() { ["0xA0000"] = body }));
        OneRowEach(Export(Map("ObjectProperty", 8, 0), pad: 4, instances: new() { ["0xB0000"] = body }));
        OneRowEach(Export(Set("ObjectProperty", 8, 0), pad: 4, instances: new() { ["0xC0000"] = body }));
    }

    [Fact]
    public void A_container_in_an_inline_struct_of_the_object_still_pads()
    {
        var holder = new LiveFieldValue
        {
            Name = "Bag", TypeName = "StructProperty", Offset = 0x40, StructDataAddr = "0x7000", StructTypeName = "FBag",
        };
        var doc = Export(holder, pad: 4, structs: new() { ["0x7000"] = new() { Inner("array") } });
        Assert.Equal(Enumerable.Range(0, 4), Slots(doc, "Inner"));
    }

    [Fact]
    public void The_container_after_a_padded_one_pads_too()
    {
        var xml = CeXmlExportService.GenerateInstanceXml("\"Game.exe\"+1000", "Obj", "UObj",
            new[] { StructArray(1), Table(Int("Damage", 0)), Map("IntProperty", 4, 0), Set("IntProperty", 4, 0), Inner("array") },
            fabricateArrayCount: 4);
        var doc = XDocument.Parse(xml);
        foreach (var name in new[] { "Items", "Stock", "Seen", "Inner" })
            Assert.Equal(Enumerable.Range(0, 4), Slots(doc, name));
        foreach (var first in new[] { StructArray(1), Table(Int("Damage", 0)), Map("IntProperty", 4, 0), Set("IntProperty", 4, 0) })
            Assert.Equal(Enumerable.Range(0, 4), Slots(XDocument.Parse(CeXmlExportService.GenerateInstanceXml(
                "\"Game.exe\"+1000", "Obj", "UObj", new[] { first, Inner("array") }, fabricateArrayCount: 4)), "Inner"));
    }

    private static LiveFieldValue Table(params LiveFieldValue[] rowFields) => new()
    {
        Name = "RowMap", TypeName = "DataTableRows", Offset = 0xB0, Size = 0,
        DataTableRowCount = 1, DataTableStructName = "RecipeRow", DataTableFNameSize = 8, DataTableStride = 24,
        DataTableRowStructAddr = "0xABC",
        DataTableRowData = new() { new() { SparseIndex = 0, RowName = "Sword", DataAddr = "0x1000", Fields = rowFields.ToList() } },
    };

    [Fact]
    public void DataTable_rows_and_what_they_hold_are_not_padded()
    {
        var doc = Export(Table(Inner("array")), pad: 4, byLive: true);
        Assert.Single(Rows(doc, "RowMap"));
        Assert.Single(Rows(doc, "Inner"));
    }

    // ----- Live Walker ----------------------------------------------------------------------------------------------

    private static async Task<(LiveWalkerViewModel Vm, MockPlatformService Platform)> OpenAsync(params LiveFieldValue[] fields)
    {
        var dump = new StubDumpService();
        for (int i = 0; i < 6; i++)
        {
            string at = $"0x{0xA0000 + i * 0x100:X}";
            dump.RegisterStruct(at, new InstanceWalkResult
            {
                Address = at, Name = $"Item_{i}", ClassName = "Item", ClassAddr = "0xC100",
                Fields = new() { Int("Level", 0x58), Int("Exp", 0x5C) },
            });
        }
        dump.RegisterStruct("0x1000", new InstanceWalkResult
        {
            Address = "0x1000", Name = "Obj_0", ClassName = "BP_Obj_C", ClassAddr = "0xC000", Fields = fields.ToList(),
        });
        var platform = new MockPlatformService(Path.GetTempPath());
        var vm = new LiveWalkerViewModel(dump, new MockLoggingService(), platform);
        await vm.NavigateToAddressCommand.ExecuteAsync("0x1000");
        return (vm, platform);
    }

    [Fact]
    public async Task Copy_CE_Field_pads_by_the_live_count_when_asked()
    {
        var (vm, platform) = await OpenAsync(Array("IntProperty", 4, 3), Map("IntProperty", 4, 0, 2));
        vm.FabricateArrayCount = 4;
        vm.FabricateByLiveCount = true;
        vm.UpdateSelectedFields(vm.Fields.ToList());
        await vm.ExportCeFieldXmlCommand.ExecuteAsync(null);
        var doc = XDocument.Parse(platform.LastClipboard!);
        Assert.Equal(Enumerable.Range(0, 8), Slots(doc, "Items"));
        Assert.Equal(Enumerable.Range(0, 8), Slots(doc, "Stock"));
    }

    [Fact]
    public async Task Copy_CE_Field_says_when_padded_rows_were_left_out_and_when_the_table_was_cut()
    {
        async Task<string> StatusAsync(int guard, int pad, int itemsAfter = 0)
        {
            var (vm, _) = await OpenAsync(itemsAfter == 0
                ? new[] { Array("IntProperty", 4, 100) }
                : new[] { Array("IntProperty", 4, 100), Array("IntProperty", 4, itemsAfter) });
            vm.FabricateArrayCount = pad;
            vm.UpdateSelectedFields(vm.Fields.ToList());
            using var scope = CeXmlExportService.OverrideEmitCharBudgetForTest(guard);
            await vm.ExportCeFieldXmlCommand.ExecuteAsync(null);
            return vm.StatusText;
        }
        const string left = "padded rows were left out", cut = "Truncated";
        var whole = await StatusAsync(10_000_000, 4096);
        Assert.DoesNotContain(left, whole);
        Assert.DoesNotContain(cut, whole);
        var fewer = await StatusAsync(200_000, 4096);
        Assert.Contains(left, fewer);
        Assert.DoesNotContain(cut, fewer);
        var short_ = await StatusAsync(10_000, 0);
        Assert.Contains(cut, short_);
        Assert.DoesNotContain(left, short_);
        Assert.DoesNotContain("use Copy CE Field", short_);   // the command that was just run
        // Padding took its half and what was read after it did not fit: both are said, for less padding may be enough.
        var both = await StatusAsync(100_000, 4096, itemsAfter: 1000);
        Assert.Contains(cut, both);
        Assert.Contains(left, both);
    }

    [Fact]
    public async Task Copy_CE_XML_never_pads()
    {
        var (vm, platform) = await OpenAsync(Array("IntProperty", 4, 3), Map("IntProperty", 4, 0, 2));
        vm.FabricateArrayCount = 4;
        vm.FabricateByLiveCount = true;
        await vm.ExportCeXmlCommand.ExecuteAsync(null);
        var doc = XDocument.Parse(platform.LastClipboard!);
        Assert.Equal(new[] { 0, 1, 2 }, Slots(doc, "Items"));
        Assert.Equal(new[] { 0, 2 }, Slots(doc, "Stock"));
    }

    [Theory]
    [InlineData("Items", 0)]
    [InlineData("Items", 4)]
    [InlineData("Stock", 0)]
    [InlineData("Stock", 4)]
    [InlineData("Seen", 4)]
    [InlineData("Objects", 0)]
    [InlineData("Objects", 4)]
    [InlineData("Objects", 0, 1)]
    [InlineData("Objects", 4, 1)]
    public async Task Items_chosen_in_a_container_view_are_copied_alone(string name, int pad, int drillDepth = 0)
    {
        // The rest of the container is there and was not chosen, so a row at another slot is an item left out, not
        // room for one.
        var objects = new LiveFieldValue
        {
            Name = "Objects", TypeName = "ArrayProperty", ArrayInnerType = "ObjectProperty", ArrayCount = 6,
            ArrayElemSize = 8, Offset = 0x20, ArrayDataAddr = "0x2000", ArrayElements = ObjectArray(6).ArrayElements,
        };
        foreach (bool byLive in new[] { false, true })
        {
            var field = name switch
            {
                "Items" => Array("IntProperty", 4, 6),
                "Stock" => Map("IntProperty", 4, 0, 1, 2, 3, 5),
                "Seen" => Set("IntProperty", 4, 0, 1, 2, 3, 5),
                _ => objects,
            };
            var (vm, platform) = await OpenAsync(field);
            vm.FabricateArrayCount = pad;
            vm.FabricateByLiveCount = byLive;
            vm.CsxDrilldownDepth = drillDepth;
            await vm.NavigateToContainerCommand.ExecuteAsync(vm.Fields.Single());
            vm.UpdateSelectedFields(vm.Fields.Where(f =>
                f.Name.StartsWith("[1]", System.StringComparison.Ordinal)
                || f.Name.StartsWith("[5]", System.StringComparison.Ordinal)).ToList());
            Assert.Equal(2, vm.SelectedFieldsCount);
            await vm.ExportCeFieldXmlCommand.ExecuteAsync(null);
            var doc = XDocument.Parse(platform.LastClipboard!);
            Assert.Equal(new[] { 1, 5 }, Slots(doc, name));
            Assert.Equal(drillDepth > 0 ? 2 : 0, doc.Descendants("CheatEntry").Count(e => Desc(e) == "Level"));
        }
    }

    [Fact]
    public async Task Struct_items_chosen_in_a_container_view_are_copied_without_padding_what_they_hold()
    {
        // These rows are written as structs of their own, not as an array's items, yet each is still an item.
        var dump = new StubDumpService();
        dump.RegisterStruct("0x1000", new InstanceWalkResult
        {
            Address = "0x1000", Name = "Obj_0", ClassName = "BP_Obj_C", ClassAddr = "0xC000", Fields = new() { StructArray(3) },
        });
        for (int i = 0; i < 3; i++)
            dump.RegisterStruct($"0x{0x2000 + i * 0x20:X}", new InstanceWalkResult
            {
                Address = $"0x{0x2000 + i * 0x20:X}", Name = "FItem", ClassName = "FItem", ClassAddr = "0x500",
                Fields = new() { Int("Amount", 0), Inner("array") },
            });
        foreach (bool byLive in new[] { false, true })
        {
            var platform = new MockPlatformService(Path.GetTempPath());
            var vm = new LiveWalkerViewModel(dump, new MockLoggingService(), platform)
                { FabricateArrayCount = 4, FabricateByLiveCount = byLive };
            await vm.NavigateToAddressCommand.ExecuteAsync("0x1000");
            await vm.NavigateToContainerCommand.ExecuteAsync(vm.Fields.Single());
            vm.UpdateSelectedFields(vm.Fields.Take(2).ToList());
            await vm.ExportCeFieldXmlCommand.ExecuteAsync(null);
            var inner = XDocument.Parse(platform.LastClipboard!).Descendants("CheatEntry").Where(e => Desc(e) == "Inner").ToList();
            Assert.Equal(2, inner.Count);
            Assert.All(inner, e => Assert.Single(Rows(e)));
        }
    }

    [Fact]
    public async Task A_delegate_chosen_in_a_container_view_keeps_the_address_the_whole_array_gives_it()
    {
        // A checked build puts an 8-byte access detector ahead of each element's own data.
        var field = new LiveFieldValue
        {
            Name = "Items", TypeName = "ArrayProperty", ArrayInnerType = "DelegateProperty", ArrayCount = 2, ArrayElemSize = 24,
            ArrayElemDelegatePad = 8, Offset = 0x20, ArrayDataAddr = "0x2000",
            ArrayElements = new() { new() { Index = 0, Value = "a" }, new() { Index = 1, Value = "b" } },
        };
        var (vm, platform) = await OpenAsync(field);
        vm.UpdateSelectedFields(vm.Fields.ToList());
        await vm.ExportCeFieldXmlCommand.ExecuteAsync(null);
        var whole = (string?)Slot(XDocument.Parse(platform.LastClipboard!), "Items", 1).Element("Address");
        Assert.Equal("+20", whole);
        await vm.NavigateToContainerCommand.ExecuteAsync(vm.Fields.Single());
        vm.UpdateSelectedFields(vm.Fields.Where(f => f.Name.StartsWith("[1]", System.StringComparison.Ordinal)).ToList());
        await vm.ExportCeFieldXmlCommand.ExecuteAsync(null);
        Assert.Equal(whole, (string?)Slot(XDocument.Parse(platform.LastClipboard!), "Items", 1).Element("Address"));
    }

    [Fact]
    public async Task Every_item_chosen_in_a_container_view_pads_as_the_container_does()
    {
        var (vm, platform) = await OpenAsync(Array("IntProperty", 4, 3));
        vm.FabricateArrayCount = 6;
        await vm.NavigateToContainerCommand.ExecuteAsync(vm.Fields.Single());
        vm.UpdateSelectedFields(vm.Fields.ToList());
        await vm.ExportCeFieldXmlCommand.ExecuteAsync(null);
        Assert.Equal(Enumerable.Range(0, 6), Slots(XDocument.Parse(platform.LastClipboard!), "Items"));
    }

    [Fact]
    public void The_option_is_off_at_first_persists_and_reaches_Live_Walker()
    {
        var dir = Path.Combine(Path.GetTempPath(), $"UE5DumpPadRows_{System.Guid.NewGuid():N}");
        Directory.CreateDirectory(dir);
        try
        {
            var platform = new MockPlatformService(dir);
            MainWindowViewModel Start()
            {
                var vm = new MainWindowViewModel(pipeClient: new MockPipeClient { IsConnected = false },
                    dump: new StubDumpService(), log: new MockLoggingService(), platform: platform,
                    experimentalGate: new ExperimentalGate(platform));
                vm.InitializeOptionsPersistence(new UiOptionsStore(platform));
                return vm;
            }

            Assert.False(new UiOptionsSettings().Main.FabricateByLiveCount);
            var main = Start();
            Assert.False(main.FabricateByLiveCount);
            Assert.False(main.LiveWalker.FabricateByLiveCount);
            Assert.Equal("4", main.FabricateArrayCountLabel);

            var changed = new List<string?>();
            main.PropertyChanged += (_, e) => changed.Add(e.PropertyName);
            main.FabricateArrayCountExponent = 9;
            Assert.Contains("large", main.FabricateArrayCountLabel);
            changed.Clear();
            main.FabricateByLiveCount = true;
            Assert.True(main.LiveWalker.FabricateByLiveCount);
            // The readout beside the slider says what is in force, so the slider's own count must not stay on show.
            Assert.DoesNotContain("512 ⚠", main.FabricateArrayCountLabel);
            Assert.Contains("live count", main.FabricateArrayCountLabel);
            Assert.Contains(nameof(main.FabricateArrayCountLabel), changed);
            Assert.Contains(nameof(main.FabricateArrayCountBrush), changed);

            main.FlushOptions();
            Assert.True(new UiOptionsStore(platform).Load().Main.FabricateByLiveCount);
            var restarted = Start();
            Assert.True(restarted.FabricateByLiveCount);
            Assert.True(restarted.LiveWalker.FabricateByLiveCount);
        }
        finally { try { Directory.Delete(dir, recursive: true); } catch { /* best effort */ } }
    }
}
