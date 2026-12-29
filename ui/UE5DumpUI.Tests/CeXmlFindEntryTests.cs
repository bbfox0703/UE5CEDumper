using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Xml.Linq;
using UE5DumpUI.Models;
using UE5DumpUI.Services;
using UE5DumpUI.ViewModels;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// [CEXML-FIND-ENTRY] 2026-12-18 With the export's "Find entry" option on, Copy CE XML / Copy CE Field put a Find
/// entry first inside each array, map and set group: an Auto Assembler record running
/// <see cref="CeFindScriptGenerator"/>'s script, which searches the records after it in its group (CeFindScriptTests
/// runs that script). Off by default. A flat list of numbers, strings or enums with at most the "skip" count of rows
/// gets none, padded rows counted: a few rows are read at a glance. Groups whose items are groups (structs, objects,
/// map entries, DataTable rows) always get one. The count records stay outside the group, so the search never sees
/// them.
/// </summary>
public class CeXmlFindEntryTests
{
    private static readonly string FindDesc = $"\"{CeFindScriptGenerator.Description}\"";

    private static string InstanceXml(IReadOnlyList<LiveFieldValue> fields, bool find = true, int skip = 8,
                                      int fabricate = 0) =>
        CeXmlExportService.GenerateInstanceXml("\"Game.exe\"+1000", "Obj", "UObj", fields,
            fabricateArrayCount: fabricate, ceFindEntries: find, ceFindSkipFlatUpTo: skip);

    private static XElement Entry(XDocument doc, string desc) =>
        doc.Descendants("CheatEntry").Single(e => (string?)e.Element("Description") == $"\"{desc}\"");

    private static List<XElement> FindEntries(XDocument doc) =>
        doc.Descendants("CheatEntry").Where(e => (string?)e.Element("Description") == FindDesc).ToList();

    /// <summary>The group's first child is a Find entry, and the group has no other.</summary>
    private static void AssertFindFirstIn(XElement group)
    {
        var kids = group.Element("CheatEntries")!.Elements("CheatEntry").ToList();
        Assert.NotEmpty(kids);
        Assert.Equal(FindDesc, (string?)kids[0].Element("Description"));
        Assert.Single(kids, k => (string?)k.Element("Description") == FindDesc);
        AssertIsTheFindScript(kids[0]);
    }

    private static void AssertIsTheFindScript(XElement entry)
    {
        Assert.Equal("Auto Assembler Script", (string?)entry.Element("VariableType"));
        Assert.Equal(CeFindScriptGenerator.Build().Trim(), ((string?)entry.Element("AssemblerScript"))?.Trim());
        Assert.Null(entry.Element("Address"));
        Assert.Null(entry.Element("CheatEntries"));
    }

    private static void AssertNoFindIn(XElement group)
    {
        var kids = group.Element("CheatEntries")?.Elements("CheatEntry") ?? Enumerable.Empty<XElement>();
        Assert.DoesNotContain(kids, k => (string?)k.Element("Description") == FindDesc);
    }

    private static LiveFieldValue IntArray(int count, string name = "Counts", int offset = 0x20) => new()
    {
        Name = name, TypeName = "ArrayProperty", ArrayInnerType = "IntProperty",
        ArrayCount = count, ArrayElemSize = 4, Offset = offset,
        ArrayElements = Enumerable.Range(0, count).Select(i => new ArrayElementValue { Index = i, Value = $"{i}" }).ToList(),
    };

    private static LiveFieldValue StringArray(int count) => new()
    {
        Name = "Names", TypeName = "ArrayProperty", ArrayInnerType = "StrProperty",
        ArrayCount = count, ArrayElemSize = 16, Offset = 0x60, Size = 16,
        ArrayElements = Enumerable.Range(0, count).Select(i => new ArrayElementValue { Index = i, Value = $"N{i}" }).ToList(),
    };

    private static LiveFieldValue StructArray(int count) => new()
    {
        Name = "Items", TypeName = "ArrayProperty", ArrayInnerType = "StructProperty", ArrayStructType = "FItem",
        ArrayCount = count, ArrayElemSize = 8, Offset = 0x30,
        ArrayElements = Enumerable.Range(0, count).Select(i => new ArrayElementValue
        {
            Index = i, StructFields = new() { new() { Name = "Amount", TypeName = "IntProperty", Offset = 0, Size = 4 } },
        }).ToList(),
    };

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

    private static LiveFieldValue RowMap() => new()
    {
        Name = "RowMap", TypeName = "DataTableRows", Offset = 0xB0, Size = 0,
        DataTableRowCount = 1, DataTableStructName = "RecipeRow",
        DataTableFNameSize = 8, DataTableStride = 24, DataTableRowStructAddr = "0xABC",
        DataTableRowData = new List<DataTableRowInfo>
        {
            new() { SparseIndex = 0, RowName = "Recipe_Sword", DataAddr = "0x1000",
                    Fields = new List<LiveFieldValue> { new() { Name = "Damage", TypeName = "FloatProperty", Offset = 0, Size = 4 } } },
        },
    };

    [Fact]
    public void Off_by_default_no_group_gets_one()
    {
        var xml = CeXmlExportService.GenerateInstanceXml("\"Game.exe\"+1000", "Obj", "UObj",
            new[] { IntArray(20), StructArray(2), Map(2), Set(20), RowMap() });
        Assert.DoesNotContain(CeFindScriptGenerator.Description, xml);
        Assert.DoesNotContain("Auto Assembler Script", xml);
    }

    [Fact]
    public void A_map_a_struct_array_and_a_DataTable_get_one_first_in_their_group_however_short()
    {
        var doc = XDocument.Parse(InstanceXml(new[] { StructArray(1), Map(1), RowMap() }, skip: 256));
        AssertFindFirstIn(Entry(doc, "Items"));
        AssertFindFirstIn(Entry(doc, "Stock"));
        AssertFindFirstIn(Entry(doc, "RowMap"));
        Assert.Equal(3, FindEntries(doc).Count);
    }

    private static LiveFieldValue ObjectArray() => new()
    {
        Name = "Actors", TypeName = "ArrayProperty", ArrayInnerType = "ObjectProperty", ArrayCount = 1,
        ArrayElemSize = 8, Offset = 0x20, ArrayDataAddr = "0x2000",
        ArrayElements = new() { new() { Index = 0, PtrAddress = "0x5000", PtrName = "A", PtrClassName = "AActor" } },
    };

    [Fact]
    public void An_object_array_with_its_objects_drilled_gets_one_however_short()
    {
        var resolved = new Dictionary<string, List<LiveFieldValue>>
        {
            ["0x5000"] = new() { new() { Name = "Health", TypeName = "FloatProperty", Offset = 0x10, Size = 4 } },
        };
        var doc = XDocument.Parse(CeXmlExportService.GenerateInstanceXml("\"Game.exe\"+1000", "Obj", "UObj",
            new[] { ObjectArray() }, resolvedInstances: resolved, ceFindEntries: true, ceFindSkipFlatUpTo: 256));
        AssertFindFirstIn(Entry(doc, "Actors"));
    }

    [Fact]
    public void An_object_array_with_nothing_drilled_is_a_flat_list_of_pointers()
    {
        var doc = XDocument.Parse(InstanceXml(new[] { ObjectArray() }));
        AssertNoFindIn(Entry(doc, "Actors"));
        var every = XDocument.Parse(InstanceXml(new[] { ObjectArray() }, skip: 0));
        AssertFindFirstIn(Entry(every, "Actors"));
    }

    [Theory]
    [InlineData(8, 8, false)]   // at most the skip count: none
    [InlineData(9, 8, true)]
    [InlineData(1, 0, true)]    // 0 = every list gets one
    [InlineData(3, 2, true)]
    public void A_flat_number_list_gets_one_only_past_the_skip_count(int rows, int skip, bool expected)
    {
        var doc = XDocument.Parse(InstanceXml(new[] { IntArray(rows) }, skip: skip));
        if (expected) AssertFindFirstIn(Entry(doc, "Counts"));
        else AssertNoFindIn(Entry(doc, "Counts"));
    }

    [Theory]
    [InlineData(8, false)]
    [InlineData(9, true)]
    public void A_flat_string_list_follows_the_same_rule(int rows, bool expected)
    {
        var doc = XDocument.Parse(InstanceXml(new[] { StringArray(rows) }));
        if (expected) AssertFindFirstIn(Entry(doc, "Names"));
        else AssertNoFindIn(Entry(doc, "Names"));
    }

    [Theory]
    [InlineData(8, false)]
    [InlineData(9, true)]
    public void A_flat_set_follows_the_same_rule(int rows, bool expected)
    {
        var doc = XDocument.Parse(InstanceXml(new[] { Set(rows) }));
        if (expected) AssertFindFirstIn(Entry(doc, "Seen"));
        else AssertNoFindIn(Entry(doc, "Seen"));
    }

    [Fact]
    public void Padded_rows_count_toward_the_skip()
    {
        // Copy CE Field pads a 3-item list to 16 rows: 16 rows are past a skip of 8.
        var doc = XDocument.Parse(InstanceXml(new[] { IntArray(3), StringArray(3) }, fabricate: 16));
        AssertFindFirstIn(Entry(doc, "Counts"));
        AssertFindFirstIn(Entry(doc, "Names"));
    }

    [Fact]
    public void An_empty_container_gets_none()
    {
        var doc = XDocument.Parse(InstanceXml(new[] { IntArray(0), StructArray(0), Map(0), Set(0) }, skip: 0));
        Assert.Empty(FindEntries(doc));
    }

    [Fact]
    public void The_count_records_stay_outside_the_group_it_searches()
    {
        var doc = XDocument.Parse(InstanceXml(new[] { Map(2) }));
        var group = Entry(doc, "Stock");
        AssertFindFirstIn(group);
        Assert.DoesNotContain(group.Descendants("CheatEntry"),
            e => ((string?)e.Element("Description") ?? "").Contains(CeXmlExportService.CountRecordNotEdit,
                System.StringComparison.Ordinal));
    }

    [Fact]
    public void Each_takes_an_id_no_other_record_has()
    {
        var doc = XDocument.Parse(InstanceXml(new[] { StructArray(2), Map(2), RowMap(), IntArray(20) }));
        Assert.Equal(4, FindEntries(doc).Count);
        var ids = doc.Descendants("CheatEntry").Select(e => (string?)e.Element("ID")).ToList();
        Assert.Equal(ids.Count, ids.Distinct().Count());
    }

    [Fact]
    public void A_skip_past_the_maximum_counts_as_the_maximum()
    {
        var at = XDocument.Parse(InstanceXml(new[] { IntArray(257) }, skip: 100_000));
        AssertFindFirstIn(Entry(at, "Counts"));
        var under = XDocument.Parse(InstanceXml(new[] { IntArray(256) }, skip: 100_000));
        AssertNoFindIn(Entry(under, "Counts"));
        var negative = XDocument.Parse(InstanceXml(new[] { IntArray(1) }, skip: -5));
        AssertFindFirstIn(Entry(negative, "Counts"));
    }

    [Fact]
    public void The_hierarchical_and_AOB_wrapped_exports_carry_them_and_the_AOB_script_is_still_the_one_extracted()
    {
        var crumbs = new List<BreadcrumbItem>
        {
            new() { Address = "0x1000", Label = "GWorld", FieldName = "GWorld", IsPointerDeref = true },
        };
        var fields = new[] { Map(1) };
        var hier = CeXmlExportService.GenerateHierarchicalXml("\"Game.exe\"+1000", "GWorld", crumbs, fields,
            ceFindEntries: true);
        var aob = CeXmlExportService.GenerateAobWrappedXml("GWorld", crumbs, fields, aob: "48 8B 1D ?? ?? ?? ??",
            aobPos: 3, aobLen: 7, moduleName: "Game.exe", ceFindEntries: true);
        foreach (var xml in new[] { hier, aob })
            AssertFindFirstIn(Entry(XDocument.Parse(xml), "Stock"));

        var extracted = CeXmlExportService.ExtractAssemblerScript(aob);
        Assert.Contains("ue5_scan_module", extracted, System.StringComparison.OrdinalIgnoreCase);
        Assert.DoesNotContain("inputQuery", extracted, System.StringComparison.Ordinal);
    }

    [Fact]
    public void A_struct_array_whose_fields_are_unknown_gets_one_for_the_rows_a_user_adds()
    {
        var items = new LiveFieldValue
        {
            Name = "Items", TypeName = "ArrayProperty", ArrayInnerType = "StructProperty", ArrayStructType = "FItem",
            ArrayCount = 2, ArrayElemSize = 8, Offset = 0x30,
            ArrayElements = new() { new() { Index = 0 }, new() { Index = 1 } },
        };
        var doc = XDocument.Parse(InstanceXml(new[] { items }, skip: 256));
        AssertFindFirstIn(Entry(doc, "Items"));
    }

    [Fact]
    public void Soft_and_asset_pointer_arrays_get_one_however_short()
    {
        var soft = new LiveFieldValue
        {
            Name = "AssetRefs", TypeName = "ArrayProperty", Offset = 0x100, Size = 16,
            ArrayCount = 1, ArrayInnerType = "SoftObjectProperty", ArrayElemSize = 0x28,
            SoftArrayFNameSize = 8, SoftArrayIsTopLevelAssetPath = false,
            ArrayElements = new() { new() { Index = 0, Value = "/Game/Items/IT_Potion.IT_Potion", RawIntValue = 1234 } },
        };
        var asset = new LiveFieldValue
        {
            Name = "OldRefs", TypeName = "ArrayProperty", Offset = 0x140, Size = 16,
            ArrayCount = 1, ArrayInnerType = "AssetObjectProperty", ArrayElemSize = 0x20,
            ArrayElements = new() { new() { Index = 0, Value = "/Game/Maps/PreGame.PreGame" } },
        };
        var doc = XDocument.Parse(InstanceXml(new[] { soft, asset }, skip: 256));
        AssertFindFirstIn(Entry(doc, "AssetRefs"));
        AssertFindFirstIn(Entry(doc, "OldRefs"));
    }

    [Fact]
    public void A_set_of_structs_always_gets_one_and_a_set_of_strings_follows_the_flat_rule()
    {
        var structs = new LiveFieldValue
        {
            Name = "Slots", TypeName = "SetProperty", Offset = 0xA0, Size = 80,
            SetCount = 1, SetElemType = "StructProperty", SetElemSize = 8, SetElemStructType = "FSlot",
            SetElements = new() { new() { Index = 0 } },
        };
        var strings = new LiveFieldValue
        {
            Name = "Tags", TypeName = "SetProperty", Offset = 0xF0, Size = 80,
            SetCount = 2, SetElemType = "StrProperty", SetElemSize = 16,
            SetElements = new() { new() { Index = 0, Key = "a" }, new() { Index = 1, Key = "b" } },
        };
        var doc = XDocument.Parse(InstanceXml(new[] { structs, strings }, skip: 8));
        AssertFindFirstIn(Entry(doc, "Slots"));
        AssertNoFindIn(Entry(doc, "Tags"));
        var every = XDocument.Parse(InstanceXml(new[] { strings }, skip: 1));
        AssertFindFirstIn(Entry(every, "Tags"));
    }

    /// <summary>A container view's breadcrumb kept in the spine, as Copy CE Field keeps it for selected struct elements
    /// and Copy CE XML for a view reached from a path.</summary>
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

    /// <summary>The element rows a container view shows: struct elements, or single values.</summary>
    private static LiveFieldValue[] StructRows(int n) => Enumerable.Range(0, n).Select(i => new LiveFieldValue
        { Name = $"[{i}]", TypeName = "StructProperty", StructTypeName = "FItem", Offset = i * 8, Size = 8,
          StructDataAddr = $"0x{0x3000 + i * 8:X}" }).ToArray();

    private static LiveFieldValue[] IntRows(int n) => Enumerable.Range(0, n).Select(i => new LiveFieldValue
        { Name = $"[{i}]", TypeName = "IntProperty", Offset = i * 4, Size = 4 }).ToArray();

    /// <summary>Copy CE XML of a spine, nested and folded (Collapse chain), through both generators that take one.</summary>
    private static IEnumerable<string> SpineExports(List<BreadcrumbItem> crumbs, LiveFieldValue[] rows, int skip = 8)
    {
        foreach (bool fold in new[] { false, true })
        {
            yield return CeXmlExportService.GenerateHierarchicalXml("\"Game.exe\"+1000", "GWorld", crumbs, rows,
                flattenChain: fold, ceFindEntries: true, ceFindSkipFlatUpTo: skip);
            yield return CeXmlExportService.GenerateAobWrappedXml("GWorld", crumbs, rows,
                aob: "48 8B 1D ?? ?? ?? ??", aobPos: 3, aobLen: 7, moduleName: "Game.exe",
                flattenChain: fold, ceFindEntries: true, ceFindSkipFlatUpTo: skip);
        }
    }

    /// <summary>The group that holds the rows: the one whose children include the first row.</summary>
    private static XElement RowsGroup(XDocument doc) =>
        doc.Descendants("CheatEntry").Single(e => (string?)e.Element("Description") == "\"[0]\"").Parent!.Parent!;

    /// <summary>A spine long enough to fold: GWorld, a pointer crumb, then the container view.</summary>
    private static List<BreadcrumbItem> LongSpineThrough(LiveFieldValue? container)
    {
        var crumbs = SpineThrough(container);
        crumbs.Insert(1, new() { Address = "0x1800", Label = "GameState", FieldName = "GameState", FieldOffset = 0x20,
                                 IsPointerDeref = true });
        return crumbs;
    }

    [Fact]
    public void The_last_breadcrumb_a_container_view_gets_one_nested_or_folded()
    {
        foreach (var container in new[] { StructArray(2), null })
            foreach (var xml in SpineExports(LongSpineThrough(container), StructRows(2)))
            {
                var doc = XDocument.Parse(xml);
                AssertFindFirstIn(RowsGroup(doc));
                Assert.Single(FindEntries(doc));
            }
    }

    [Fact]
    public void The_last_breadcrumb_holding_single_values_follows_the_skip_rule()
    {
        foreach (var xml in SpineExports(LongSpineThrough(null), IntRows(3)))
            Assert.Empty(FindEntries(XDocument.Parse(xml)));
        foreach (var xml in SpineExports(LongSpineThrough(null), IntRows(3), skip: 2))
            AssertFindFirstIn(RowsGroup(XDocument.Parse(xml)));
    }

    [Fact]
    public void A_container_breadcrumb_with_another_after_it_gets_none()
    {
        // Its group holds only the next breadcrumb, a path to one element, not the items.
        var crumbs = SpineThrough(StructArray(2));
        crumbs.Add(new() { Address = "0x2010", Label = "[2]", FieldName = "[2]", FieldOffset = 0x10 });
        foreach (var xml in SpineExports(crumbs, ElementFields, skip: 0))
            Assert.Empty(FindEntries(XDocument.Parse(xml)));
    }

    [Fact]
    public void Each_generator_takes_both_options_from_its_own_call()
    {
        var crumbs = new List<BreadcrumbItem>
        {
            new() { Address = "0x1000", Label = "GWorld", FieldName = "GWorld", IsPointerDeref = true },
        };
        string Hier(bool on, int skip, LiveFieldValue f) => CeXmlExportService.GenerateHierarchicalXml(
            "\"Game.exe\"+1000", "GWorld", crumbs, new[] { f }, ceFindEntries: on, ceFindSkipFlatUpTo: skip);
        string Aob(bool on, int skip, LiveFieldValue f) => CeXmlExportService.GenerateAobWrappedXml("GWorld", crumbs,
            new[] { f }, aob: "48 8B 1D ?? ?? ?? ??", aobPos: 3, aobLen: 7, moduleName: "Game.exe",
            ceFindEntries: on, ceFindSkipFlatUpTo: skip);
        string Inst(bool on, int skip, LiveFieldValue f) => InstanceXml(new[] { f }, find: on, skip: skip);

        foreach (var gen in new System.Func<bool, int, LiveFieldValue, string>[] { Hier, Aob, Inst })
        {
            // Each call after one that left the other value behind on this thread.
            Hier(true, 0, IntArray(1));
            Assert.Empty(FindEntries(XDocument.Parse(gen(false, 8, Map(1)))));
            Hier(true, 0, IntArray(1));
            AssertNoFindIn(Entry(XDocument.Parse(gen(true, 8, IntArray(3))), "Counts"));
            Hier(false, 8, IntArray(1));
            AssertFindFirstIn(Entry(XDocument.Parse(gen(true, 0, IntArray(1))), "Counts"));
            AssertFindFirstIn(Entry(XDocument.Parse(gen(true, 100_000, IntArray(257))), "Counts"));
            AssertNoFindIn(Entry(XDocument.Parse(gen(true, 100_000, IntArray(256))), "Counts"));
        }
    }

    /// <summary>
    /// The Options flyout's "Find entry" switch and its skip count: off and 8 in a fresh window and a fresh settings
    /// model, reaching both panels that copy CE XML when they change, saved and applied again on the next start, and
    /// passed by each panel to every CE XML generator call.
    /// </summary>
    [Fact]
    public void The_options_default_off_and_8_persist_and_reach_every_CE_XML_copy()
    {
        static System.Reflection.PropertyInfo Option(object owner, string name, System.Type type)
        {
            var p = owner.GetType().GetProperty(name);
            Assert.True(p is not null && p.PropertyType == type && p.CanWrite,
                $"{owner.GetType().Name} has no settable {type.Name} {name}");
            return p!;
        }
        static bool On(object owner) => (bool)Option(owner, "CeFindEntries", typeof(bool)).GetValue(owner)!;
        static int Skip(object owner) => (int)Option(owner, "CeFindSkipFlatUpTo", typeof(int)).GetValue(owner)!;

        var dir = Path.Combine(Path.GetTempPath(), $"UE5DumpFindEntries_{System.Guid.NewGuid():N}");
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

            var fresh = new UiOptionsSettings().Main;
            Assert.False(On(fresh));
            Assert.Equal(8, Skip(fresh));
            var main = Start();
            foreach (object o in new object[] { main, main.LiveWalker, main.InstanceFinder })
            {
                Assert.False(On(o));
                Assert.Equal(8, Skip(o));
            }

            Option(main, "CeFindEntries", typeof(bool)).SetValue(main, true);
            Option(main, "CeFindSkipFlatUpTo", typeof(int)).SetValue(main, 3);
            Assert.True(On(main.LiveWalker));
            Assert.True(On(main.InstanceFinder));
            Assert.Equal(3, Skip(main.LiveWalker));
            Assert.Equal(3, Skip(main.InstanceFinder));
            main.FlushOptions();
            var saved = new UiOptionsStore(platform).Load().Main;
            Assert.True(On(saved));
            Assert.Equal(3, Skip(saved));

            var restarted = Start();
            foreach (object o in new object[] { restarted, restarted.LiveWalker, restarted.InstanceFinder })
            {
                Assert.True(On(o));
                Assert.Equal(3, Skip(o));
            }
        }
        finally { try { Directory.Delete(dir, recursive: true); } catch { /* best effort */ } }

        // Read as text: a panel builds its generator call from live state no unit test can stand up, so the check is
        // that every call names both options.
        var root = new DirectoryInfo(System.AppContext.BaseDirectory);
        while (root is not null && !File.Exists(Path.Combine(root.FullName, "build.ps1"))) root = root.Parent;
        Assert.NotNull(root);
        foreach (var panel in new[] { "LiveWalkerViewModel.cs", "InstanceFinderViewModel.cs" })
        {
            var src = File.ReadAllText(Path.Combine(root!.FullName, "ui", "UE5DumpUI", "ViewModels", panel));
            var calls = System.Text.RegularExpressions.Regex.Matches(src,
                @"CeXmlExportService\.Generate(?:Hierarchical|Instance|AobWrapped)Xml\(");
            Assert.NotEmpty(calls);
            foreach (System.Text.RegularExpressions.Match call in calls)
            {
                int depth = 0, end = call.Index + call.Length - 1;
                for (; end < src.Length; end++)
                {
                    if (src[end] == '(') depth++;
                    else if (src[end] == ')' && --depth == 0) break;
                }
                var callText = src[call.Index..end];
                Assert.Contains("ceFindEntries: CeFindEntries", callText, System.StringComparison.Ordinal);
                Assert.Contains("ceFindSkipFlatUpTo: CeFindSkipFlatUpTo", callText, System.StringComparison.Ordinal);
            }
        }
    }
}
