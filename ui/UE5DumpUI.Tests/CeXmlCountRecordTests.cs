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
/// [CEXML-COUNT-RECORDS] 2026-12-13 Copy CE XML / Copy CE Field put a container's live count in the table, beside the
/// group of its items: a TArray's <c>Num</c> (+0x8), and for a TMap / TSet the <c>Num</c> of its element array (+0x8)
/// and its <c>NumFreeIndices</c> (+0x34) -- the live count is the difference, which CE cannot compute. Beside the
/// fabricated empty slots they tell the user which rows hold items. Writing a <c>Num</c> past the array's capacity
/// crashes the game, so each Description says the record is not to be edited (the maintainer chose a label over a
/// read-only mechanism). A container group dereferences its <c>Data</c> pointer, so its children are relative to the
/// items: the count records are its SIBLINGS, just before it, at the container's own offset plus the header's.
/// </summary>
public class CeXmlCountRecordTests
{
    private const string NotEdit = "read only - do not edit";

    private static string InstanceXml(params LiveFieldValue[] fields) =>
        CeXmlExportService.GenerateInstanceXml("\"Game.exe\"+1000", "Obj", "UObj", fields);

    /// <summary>The one CheatEntry whose Description is <paramref name="desc"/> (CE quotes it).</summary>
    private static XElement Entry(XDocument doc, string desc) =>
        doc.Descendants("CheatEntry").Single(e => (string?)e.Element("Description") == $"\"{desc}\"");

    private static XElement? Find(XDocument doc, string desc) =>
        doc.Descendants("CheatEntry").SingleOrDefault(e => (string?)e.Element("Description") == $"\"{desc}\"");

    private static void AssertPlainIntRecord(XElement rec, string address)
    {
        Assert.Equal(address, (string?)rec.Element("Address"));
        Assert.Equal("4 Bytes", (string?)rec.Element("VariableType"));
        Assert.Equal("1", (string?)rec.Element("ShowAsSigned"));
        Assert.Null(rec.Element("Offsets"));   // read in the container's own header, not through Data
        Assert.Null(rec.Element("CheatEntries"));
    }

    /// <summary>Each record sits in the same list as the group and the group follows them, in this order, and the
    /// container has no other count record in that list.</summary>
    private static void AssertSiblingsBefore(XElement group, params XElement[] records)
    {
        var list = group.Parent!.Elements("CheatEntry").ToList();
        int g = list.IndexOf(group);
        string name = ((string)group.Element("Description")!).Trim('"');
        Assert.Equal(records.Length, list.Count(e =>
            ((string?)e.Element("Description") ?? "").StartsWith($"\"{name}.", System.StringComparison.Ordinal)
            && ((string?)e.Element("Description") ?? "").Contains(NotEdit, System.StringComparison.Ordinal)));
        for (int i = 0; i < records.Length; i++)
        {
            Assert.Same(group.Parent, records[i].Parent);
            Assert.Equal(g - records.Length + i, list.IndexOf(records[i]));
        }
    }

    // ----- TArray ---------------------------------------------------------------------------------------------------

    private static LiveFieldValue IntArray(int count) => new()
    {
        Name = "Counts", TypeName = "ArrayProperty", ArrayInnerType = "IntProperty",
        ArrayCount = count, ArrayElemSize = 4, Offset = 0x20,
        ArrayElements = Enumerable.Range(0, count).Select(i => new ArrayElementValue { Index = i, Value = $"{i}" }).ToList(),
    };

    public static TheoryData<int> ArrayShapes => new() { 0, 1, 2, 3, 4 };

    /// <summary>Every branch EmitArrayProperty takes: inline scalars, an empty array (a placeholder group), object
    /// pointers, structs with resolved fields and structs without.</summary>
    private static LiveFieldValue ArrayOfShape(int shape) => shape switch
    {
        0 => IntArray(2),
        1 => IntArray(0),
        2 => new()
        {
            Name = "Counts", TypeName = "ArrayProperty", ArrayInnerType = "ObjectProperty",
            ArrayCount = 1, ArrayElemSize = 8, Offset = 0x20, ArrayDataAddr = "0x2000",
            ArrayElements = new() { new() { Index = 0, PtrAddress = "0x0" } },
        },
        3 => new()
        {
            Name = "Counts", TypeName = "ArrayProperty", ArrayInnerType = "StructProperty", ArrayStructType = "FItem",
            ArrayCount = 1, ArrayElemSize = 8, Offset = 0x20,
            ArrayElements = new()
            {
                new() { Index = 0, StructFields = new() { new() { Name = "Amount", TypeName = "IntProperty", Offset = 0, Size = 4 } } },
            },
        },
        _ => new()
        {
            Name = "Counts", TypeName = "ArrayProperty", ArrayInnerType = "StructProperty", ArrayStructType = "FItem",
            ArrayCount = 2, ArrayElemSize = 8, Offset = 0x20,
            ArrayElements = new() { new() { Index = 0 }, new() { Index = 1 } },
        },
    };

    [Theory]
    [MemberData(nameof(ArrayShapes))]
    public void An_array_carries_its_Num_just_before_its_group(int shape)
    {
        var doc = XDocument.Parse(InstanceXml(ArrayOfShape(shape)));

        var num = Entry(doc, $"Counts.Num ({NotEdit})");
        AssertPlainIntRecord(num, "+28");
        AssertSiblingsBefore(Entry(doc, "Counts"), num);
    }

    [Fact]
    public void The_count_records_take_ids_no_other_record_has()
    {
        var doc = XDocument.Parse(InstanceXml(IntArray(2), Map(1), Set(1)));
        var ids = doc.Descendants("CheatEntry").Select(e => (string?)e.Element("ID")).ToList();
        Assert.Equal(ids.Count, ids.Distinct().Count());
    }

    [Theory]
    [InlineData("MulticastInlineDelegateProperty")]
    [InlineData("MulticastDelegateProperty")]
    public void A_multicast_delegate_has_no_count_record(string typeName)
    {
        // Its invocation list is a TArray too, but not a container the user fills, and CeXmlDelegatePadTests pins the
        // addresses around it.
        var xml = InstanceXml(new LiveFieldValue
        {
            Name = "OnClicked", TypeName = typeName, Offset = 0x2C0, Size = 16,
            ArrayCount = 1, ArrayInnerType = "DelegateProperty", ArrayElemSize = 16,
        });
        Assert.DoesNotContain(".Num (", xml);
        Assert.DoesNotContain(NotEdit, xml);
    }

    [Fact]
    public void The_offset_and_type_options_decorate_a_count_record_like_any_other()
    {
        var xml = CeXmlExportService.GenerateInstanceXml("\"Game.exe\"+1000", "Obj", "UObj",
                                                         new[] { IntArray(1), Map(1) },
                                                         descShowOffset: true, descShowType: true);
        var doc = XDocument.Parse(xml);
        AssertPlainIntRecord(Entry(doc, $"Counts.Num ({NotEdit}) (28, int32)"), "+28");
        AssertPlainIntRecord(Entry(doc, $"Stock.Num (slots, {NotEdit}) (58, int32)"), "+58");
        AssertPlainIntRecord(Entry(doc, $"Stock.NumFreeIndices (live = Num - this, {NotEdit}) (84, int32)"), "+84");
    }

    // ----- TMap / TSet ----------------------------------------------------------------------------------------------

    private static LiveFieldValue Map(int count) => new()
    {
        Name = "Stock", TypeName = "MapProperty", Offset = 0x50, Size = 80,
        MapCount = count, MapKeyType = "IntProperty", MapValueType = "IntProperty",
        MapKeySize = 4, MapValueSize = 4, MapValueOffset = 4, MapDataAddr = "0x9000",
        MapElements = Enumerable.Range(0, count)
            .Select(i => new ContainerElementValue { Index = i, Key = $"{i}", Value = "7", ValueHex = "07000000" }).ToList(),
    };

    private static LiveFieldValue Set(int count) => new()
    {
        Name = "Seen", TypeName = "SetProperty", Offset = 0xA0, Size = 80,
        SetCount = count, SetElemType = "IntProperty", SetElemSize = 4,
        SetElements = Enumerable.Range(0, count).Select(i => new ContainerElementValue { Index = i, Key = $"{i}" }).ToList(),
    };

    [Theory]
    [InlineData(1)]
    [InlineData(0)]   // the placeholder group of an empty map
    public void A_map_carries_its_element_arrays_Num_and_NumFreeIndices(int count)
    {
        var doc = XDocument.Parse(InstanceXml(Map(count)));

        var num = Entry(doc, $"Stock.Num (slots, {NotEdit})");
        var free = Entry(doc, $"Stock.NumFreeIndices (live = Num - this, {NotEdit})");
        AssertPlainIntRecord(num, "+58");
        AssertPlainIntRecord(free, "+84");
        AssertSiblingsBefore(Entry(doc, "Stock"), num, free);
    }

    [Theory]
    [InlineData(1)]
    [InlineData(0)]
    public void A_set_carries_its_element_arrays_Num_and_NumFreeIndices(int count)
    {
        var doc = XDocument.Parse(InstanceXml(Set(count)));

        var num = Entry(doc, $"Seen.Num (slots, {NotEdit})");
        var free = Entry(doc, $"Seen.NumFreeIndices (live = Num - this, {NotEdit})");
        AssertPlainIntRecord(num, "+A8");
        AssertPlainIntRecord(free, "+D4");
        AssertSiblingsBefore(Entry(doc, "Seen"), num, free);
    }

    // ----- nesting --------------------------------------------------------------------------------------------------

    [Fact]
    public void A_container_in_a_DataTable_row_counts_from_the_row()
    {
        var fields = new[]
        {
            new LiveFieldValue
            {
                Name = "RowMap", TypeName = "DataTableRows", Offset = 0xB0, Size = 0,
                DataTableRowCount = 1, DataTableStructName = "RecipeRow",
                DataTableFNameSize = 8, DataTableStride = 24, DataTableRowStructAddr = "0xABC",
                DataTableRowData = new List<DataTableRowInfo>
                {
                    new() { SparseIndex = 0, RowName = "Recipe_Sword", DataAddr = "0x1000",
                            Fields = new List<LiveFieldValue> { IntArray(1), Map(1) } },
                },
            },
        };
        var doc = XDocument.Parse(InstanceXml(fields));

        var row = Entry(doc, "[0] Recipe_Sword");
        var num = Entry(doc, $"Counts.Num ({NotEdit})");
        var free = Entry(doc, $"Stock.NumFreeIndices (live = Num - this, {NotEdit})");
        AssertPlainIntRecord(num, "+28");
        AssertPlainIntRecord(free, "+84");
        Assert.Same(row, num.Parent!.Parent);
        Assert.Same(row, free.Parent!.Parent);
    }

    // ----- every generator, and both panels --------------------------------------------------------------------------

    [Fact]
    public void The_hierarchical_and_AOB_wrapped_exports_carry_them_too()
    {
        var crumbs = new List<BreadcrumbItem>
        {
            new() { Address = "0x1000", Label = "GWorld", FieldName = "GWorld", IsPointerDeref = true },
        };
        var fields = new[] { IntArray(1), Map(1) };

        foreach (var xml in new[]
                 {
                     CeXmlExportService.GenerateHierarchicalXml("\"Game.exe\"+1000", "GWorld", crumbs, fields),
                     CeXmlExportService.GenerateAobWrappedXml("GWorld", crumbs, fields, aob: "48 8B 1D ?? ?? ?? ??",
                                                              aobPos: 3, aobLen: 7, moduleName: "Game.exe"),
                 })
        {
            var doc = XDocument.Parse(xml);
            var num = Entry(doc, $"Counts.Num ({NotEdit})");
            var slots = Entry(doc, $"Stock.Num (slots, {NotEdit})");
            var free = Entry(doc, $"Stock.NumFreeIndices (live = Num - this, {NotEdit})");
            AssertPlainIntRecord(num, "+28");
            AssertPlainIntRecord(slots, "+58");
            AssertPlainIntRecord(free, "+84");
            AssertSiblingsBefore(Entry(doc, "Counts"), num);
            AssertSiblingsBefore(Entry(doc, "Stock"), slots, free);
        }
    }

    [Fact]
    public void A_DataTables_RowMap_carries_its_Num_and_NumFreeIndices()
    {
        var doc = XDocument.Parse(InstanceXml(new LiveFieldValue
        {
            Name = "RowMap", TypeName = "DataTableRows", Offset = 0xB0, Size = 0,
            DataTableRowCount = 1, DataTableStructName = "RecipeRow",
            DataTableFNameSize = 8, DataTableStride = 24, DataTableRowStructAddr = "0xABC",
            DataTableRowData = new List<DataTableRowInfo>
            {
                new() { SparseIndex = 0, RowName = "Recipe_Sword", DataAddr = "0x1000",
                        Fields = new List<LiveFieldValue> { new() { Name = "Damage", TypeName = "FloatProperty", Offset = 0, Size = 4 } } },
            },
        }));

        var num = Entry(doc, $"RowMap.Num (slots, {NotEdit})");
        var free = Entry(doc, $"RowMap.NumFreeIndices (live = Num - this, {NotEdit})");
        AssertPlainIntRecord(num, "+B8");
        AssertPlainIntRecord(free, "+E4");
        AssertSiblingsBefore(Entry(doc, "RowMap"), num, free);
    }

    /// <summary>A container view's breadcrumb, as Copy CE Field keeps it in the spine for selected struct elements and
    /// Copy CE XML does for whatever the container view shows.</summary>
    private static List<BreadcrumbItem> SpineThrough(LiveFieldValue? container) => new()
    {
        new() { Address = "0x1000", Label = "GWorld", FieldName = "GWorld", IsPointerDeref = true },
        new()
        {
            Address = "0x2000", Label = "Items [2 x FItem]", FieldName = "Items", FieldOffset = 0x40,
            IsContainerView = true, ContainerField = container,
        },
    };

    private static readonly LiveFieldValue[] ElementFields =
        { new() { Name = "Amount", TypeName = "IntProperty", Offset = 0x0, Size = 4 } };

    private static IEnumerable<string> SpineExports(List<BreadcrumbItem> crumbs)
    {
        yield return CeXmlExportService.GenerateHierarchicalXml("\"Game.exe\"+1000", "GWorld", crumbs, ElementFields);
        yield return CeXmlExportService.GenerateAobWrappedXml("GWorld", crumbs, ElementFields, aob: "48 8B 1D ?? ?? ?? ??",
                                                              aobPos: 3, aobLen: 7, moduleName: "Game.exe");
    }

    [Fact]
    public void An_array_breadcrumb_in_the_spine_carries_its_Num()
    {
        var array = new LiveFieldValue
        {
            Name = "Items", TypeName = "ArrayProperty", ArrayInnerType = "StructProperty", ArrayStructType = "FItem",
            ArrayCount = 2, ArrayElemSize = 8, Offset = 0x40,
        };
        foreach (var xml in SpineExports(SpineThrough(array)))
        {
            var doc = XDocument.Parse(xml);
            var num = Entry(doc, $"Items.Num ({NotEdit})");
            AssertPlainIntRecord(num, "+48");
            AssertSiblingsBefore(Entry(doc, "Items"), num);
        }
    }

    [Fact]
    public void A_map_breadcrumb_in_the_spine_carries_its_Num_and_NumFreeIndices()
    {
        var map = Map(1);
        foreach (var xml in SpineExports(SpineThrough(map)))
        {
            var doc = XDocument.Parse(xml);
            var num = Entry(doc, $"Items.Num (slots, {NotEdit})");
            var free = Entry(doc, $"Items.NumFreeIndices (live = Num - this, {NotEdit})");
            AssertPlainIntRecord(num, "+48");
            AssertPlainIntRecord(free, "+74");
            AssertSiblingsBefore(Entry(doc, "Items"), num, free);
        }
    }

    [Fact]
    public void A_breadcrumb_built_from_a_path_does_not_say_its_header_and_gets_no_count_record()
    {
        foreach (var xml in SpineExports(SpineThrough(null)))
        {
            Assert.NotNull(Find(XDocument.Parse(xml), "Items"));
            Assert.DoesNotContain(NotEdit, xml);
        }
    }

    private static StubDumpService DumpWith(string address, params LiveFieldValue[] fields)
    {
        var dump = new StubDumpService();
        dump.RegisterStruct(address, new InstanceWalkResult
        {
            Address = address, Name = "Obj_0", ClassName = "BP_Obj_C", ClassAddr = "0xC000",
            Fields = fields.ToList(),
        });
        return dump;
    }

    [Fact]
    public async Task LiveWalker_CopyCeField_of_an_array_carries_its_Num()
    {
        var platform = new MockPlatformService(Path.GetTempPath());
        var vm = new LiveWalkerViewModel(DumpWith("0x1000", IntArray(0)), new MockLoggingService(), platform);
        await vm.NavigateToAddressCommand.ExecuteAsync("0x1000");
        vm.SelectedField = vm.Fields.Single();

        await vm.ExportCeFieldXmlCommand.ExecuteAsync(null);

        Assert.Contains($"Counts.Num ({NotEdit})", platform.LastClipboard);
    }

    [Fact]
    public async Task InstanceFinder_CopyCeXml_of_a_map_carries_its_counts()
    {
        var platform = new MockPlatformService(Path.GetTempPath());
        var vm = new InstanceFinderViewModel(DumpWith("0x10000000", Map(1)), new MockLoggingService(), platform);
        vm.SelectedInstance = new InstanceResult { Address = "0x10000000", Name = "Obj_0", ClassName = "Obj" };

        await vm.ExportCeXmlCommand.ExecuteAsync(null);

        Assert.Contains($"Stock.Num (slots, {NotEdit})", platform.LastClipboard);
        Assert.Contains($"Stock.NumFreeIndices (live = Num - this, {NotEdit})", platform.LastClipboard);
    }
}
