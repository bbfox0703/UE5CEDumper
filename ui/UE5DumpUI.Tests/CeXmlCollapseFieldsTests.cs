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
/// [CEXML-COLLAPSE-FIELDS] 2026-12-22 A drilled pointer to an object with at most N simple fields is written as one row
/// per field in the pointer's place, not as a folder. Each row must read the address the folder's row would, and keep
/// everything the folder's row carried.
/// </summary>
public class CeXmlCollapseFieldsTests
{
    private const string Target = "0xA0000";

    private static string Export(IReadOnlyList<LiveFieldValue> fields, Dictionary<string, List<LiveFieldValue>> targets,
        int max = 2, bool on = true, bool hideSystem = false, bool dedup = false, bool color = false, int pad = 0,
        bool offset = false, bool type = false) =>
        CeXmlExportService.GenerateInstanceXml("\"Game.exe\"+1000", "Obj", "UObj", fields,
            resolvedInstances: targets, collapseLeafPointers: on, collapseLeafMaxFields: max,
            excludeSystemComponents: hideSystem, dedupShared: dedup, fabricateArrayCount: pad,
            altColorEnabled: color, altRowColorEvenRgb: "0080FF", altRowColorOddRgb: "FF0000",
            descShowOffset: offset, descShowType: type);

    private static string Desc(XElement e) => ((string?)e.Element("Description") ?? "").Trim('"');

    /// <summary>The rows under the exported object, or under the group of this name.</summary>
    private static List<XElement> Rows(string xml, string? group = null)
    {
        var doc = XDocument.Parse(xml);
        var parent = group == null
            ? doc.Root!.Element("CheatEntries")!.Element("CheatEntry")!
            : doc.Descendants("CheatEntry").Single(e => Desc(e) == group);
        return parent.Element("CheatEntries")!.Elements("CheatEntry").ToList();
    }

    private static string[] Names(IEnumerable<XElement> rows) => rows.Select(Desc).ToArray();

    private static string Where(XElement e) => (string?)e.Element("Address") + "|"
        + string.Join(",", e.Element("Offsets")?.Elements("Offset").Select(o => o.Value) ?? Enumerable.Empty<string>());

    private static LiveFieldValue Pointer(string name = "Owner", int offset = 0x2C8, string to = Target) => new()
    {
        Name = name, TypeName = "ObjectProperty", Offset = offset, Size = 8,
        PtrAddress = to, PtrName = "Holder_0", PtrClassName = "UHolder",
    };

    private static LiveFieldValue Int(string name, int offset, bool guessed = false) =>
        new() { Name = name, TypeName = "IntProperty", Offset = offset, Size = 4, IsGuessed = guessed };

    private static LiveFieldValue Str(string name, int offset) =>
        new() { Name = name, TypeName = "StrProperty", Offset = offset, Size = 16 };

    private static LiveFieldValue Enum(string name, int offset) => new()
    {
        Name = name, TypeName = "EnumProperty", Offset = offset, Size = 1, EnumAddr = "0xE000",
        EnumEntries = new() { new() { Value = 0, Name = "Idle" }, new() { Value = 1, Name = "Busy" } },
    };

    private static LiveFieldValue Asset(string name, int offset) => new()
    {
        Name = name, TypeName = "ObjectProperty", Offset = offset, Size = 8, PtrAddress = "0xB0000", PtrClassName = "SoundBase",
    };

    private static Dictionary<string, List<LiveFieldValue>> To(params LiveFieldValue[] fields) => new() { [Target] = fields.ToList() };

    private static LiveFieldValue PointerArray(params string[] targets) => new()
    {
        Name = "Items", TypeName = "ArrayProperty", ArrayInnerType = "ObjectProperty", ArrayCount = targets.Length,
        ArrayElemSize = 8, Offset = 0x20, ArrayDataAddr = "0x2000",
        ArrayElements = targets.Select((t, i) => new ArrayElementValue { Index = i, PtrAddress = t, PtrClassName = "UHolder" }).ToList(),
    };

    [Theory]
    [InlineData(1, 1, true)]
    [InlineData(2, 1, false)]
    [InlineData(1, 2, true)]
    [InlineData(2, 2, true)]
    [InlineData(3, 2, false)]
    [InlineData(8, 8, true)]
    [InlineData(8, 99, true)]
    [InlineData(9, 99, false)]
    [InlineData(1, 0, true)]
    [InlineData(2, 0, false)]
    public void An_object_with_at_most_the_chosen_number_of_fields_loses_its_folder(int fields, int max, bool collapses)
    {
        var target = Enumerable.Range(0, fields).Select(i => Int($"F{i}", 0x30 + i * 4)).ToArray();
        Assert.Equal(collapses ? target.Select(f => $"Owner ▸ {f.Name}").ToArray() : new[] { "Owner" },
            Names(Rows(Export(new[] { Pointer() }, To(target), max))));
    }

    [Fact]
    public void Each_row_goes_through_the_pointer_to_its_own_field()
    {
        var rows = Rows(Export(new[] { Pointer() }, To(Str("Title", 0x30), Int("Count", 0x40)), 2));
        Assert.Equal(new[] { "Owner ▸ Title", "Owner ▸ Count" }, Names(rows));
        Assert.Equal(new[] { "+2C8|0,30", "+2C8|40" }, rows.Select(Where));   // a string has its Data pointer to follow too
        Assert.Equal(new[] { "String", "4 Bytes" }, rows.Select(r => (string?)r.Element("VariableType")));
    }

    [Fact]
    public void The_names_take_the_offset_and_type_options()
    {
        var rows = Rows(Export(new[] { Pointer() }, To(Int("A", 0x30), Int("B", 0x34)), 2, offset: true, type: true));
        Assert.All(rows, r => Assert.EndsWith(" (UHolder)", Desc(r)));
        Assert.Contains("2C8", Desc(rows[1]));
        Assert.Contains("34", Desc(rows[1]));
    }

    [Fact]
    public void Off_keeps_the_folder_whatever_the_count_says() =>
        Assert.Equal(new[] { "Owner" }, Names(Rows(Export(new[] { Pointer() }, To(Int("A", 0x30)), 8, on: false))));

    [Theory]
    [InlineData("ObjectProperty")]
    [InlineData("StructProperty")]
    [InlineData("ArrayProperty")]
    [InlineData("TextProperty")]
    public void An_object_that_holds_more_than_simple_fields_keeps_its_folder(string type)
    {
        var other = new LiveFieldValue { Name = "Other", TypeName = type, Offset = 0x38, Size = 8, PtrAddress = "0xC0000", PtrClassName = "UOther" };
        Assert.Equal(new[] { "Owner" }, Names(Rows(Export(new[] { Pointer() }, To(Int("A", 0x30), other), 8))));
    }

    [Fact]
    public void A_field_the_folder_would_not_show_is_neither_counted_nor_written()
    {
        var target = To(Int("A", 0x30), Asset("Hit", 0x38), Int("Float?", 0x40, guessed: true), Int("B", 0x44));
        var xml = Export(new[] { Pointer() }, target, 2, hideSystem: true);
        Assert.Equal(new[] { "Owner ▸ A", "Owner ▸ B" }, Names(Rows(xml)));
        Assert.Equal(1, CeXmlExportService.LastSystemFieldsSkipped);   // the status still says one was hidden
        // Shown, the sound pointer is a field of the object like any other.
        Assert.Equal(new[] { "Owner" }, Names(Rows(Export(new[] { Pointer() }, target, 8))));
        Assert.Equal(0, CeXmlExportService.LastSystemFieldsSkipped);
    }

    [Fact]
    public void A_folder_that_stays_counts_a_hidden_field_once()
    {
        Export(new[] { Pointer() }, To(Int("A", 0x30), Asset("Hit", 0x38), Int("B", 0x44)), 1, hideSystem: true);
        Assert.Equal(1, CeXmlExportService.LastSystemFieldsSkipped);
    }

    [Theory]
    [InlineData(false)]
    [InlineData(true)]
    public void An_object_that_shows_no_field_keeps_its_folder(bool asset)
    {
        var xml = Export(new[] { Pointer() }, To(asset ? Asset("Hit", 0x30) : Int("Float?", 0x30, guessed: true)), 1, hideSystem: true);
        Assert.Equal(new[] { "Owner" }, Names(Rows(xml)));   // the pointer itself must not go with its fields
        Assert.DoesNotContain("Float?", xml);
        Assert.DoesNotContain("Hit", xml);
    }

    [Theory]
    [InlineData("StrProperty", "1", "0")]
    [InlineData("Utf8StrProperty", "0", "1")]
    [InlineData("AnsiStrProperty", "0", "0")]
    public void A_string_keeps_its_encoding(string type, string unicode, string codePage)
    {
        var text = new LiveFieldValue { Name = "Title", TypeName = type, Offset = 0x30, Size = 16 };
        var row = Rows(Export(new[] { Pointer() }, To(text))).Single();
        Assert.Equal((unicode, codePage), ((string?)row.Element("Unicode"), (string?)row.Element("CodePage")));
    }

    [Theory]
    [InlineData(1)]
    [InlineData(2)]
    public void An_enum_keeps_its_names(int max)
    {
        // Two pointers: the first enum row carries the list, the second links to it by the first one's name.
        var targets = To(Enum("State", 0x30));
        targets["0xA0100"] = new() { Enum("State", 0x30) };
        var rows = Rows(Export(new[] { Pointer(), Pointer("Rival", 0x2D0, "0xA0100") }, targets, max));
        Assert.Equal(new[] { "Owner ▸ State", "Rival ▸ State" }, Names(rows).Select(CeXmlDropDownLinkTests.Unmarked));
        Assert.Contains("1:Busy", (string?)rows[0].Element("DropDownList") ?? "");
        Assert.Equal(Desc(rows[0]), ((string?)rows[1].Element("DropDownListLink") ?? "").Trim('"'));
    }

    private static string Link(XElement e) => ((string?)e.Element("DropDownListLink") ?? "").Trim('"');

    /// <summary>
    /// Cheat Engine finds a link's list by Description, and of several records with one Description the last in the table
    /// answers. So no row may be written under the name of a list it does not hold: it would take every link to it.
    /// </summary>
    [Fact]
    public void Rows_of_one_name_do_not_take_the_first_ones_list()
    {
        // Two arrays, each with a "[0] ▸ State": the second is an enum of its own, the third a number.
        LiveFieldValue Items(string name, int offset, string target) => new()
        {
            Name = name, TypeName = "ArrayProperty", ArrayInnerType = "ObjectProperty", ArrayCount = 1, ArrayElemSize = 8,
            Offset = offset, ArrayDataAddr = "0x2000",
            ArrayElements = new() { new() { Index = 0, PtrAddress = target, PtrClassName = "UHolder" } },
        };
        var other = new LiveFieldValue
        {
            Name = "State", TypeName = "EnumProperty", Offset = 0x30, Size = 1, EnumAddr = "0xE100",
            EnumEntries = new() { new() { Value = 0, Name = "Red" } },
        };
        var targets = new Dictionary<string, List<LiveFieldValue>>
        {
            ["0xA0000"] = new() { Enum("State", 0x30) }, ["0xA0100"] = new() { Enum("State", 0x30) },
            ["0xA0200"] = new() { other }, ["0xA0300"] = new() { Int("State", 0x30) }, ["0xA0400"] = new() { Str("State", 0x30) },
        };
        var fields = targets.Keys.Select((t, i) => Items($"Items{i}", 0x20 + i * 0x10, t)).Append(Enum("Mode", 0x100)).ToArray();
        var records = XDocument.Parse(Export(fields, targets, 1)).Descendants("CheatEntry").ToList();
        Assert.Equal("[0] ▸ State", CeXmlDropDownLinkTests.Unmarked(Desc(records.First(e => e.Element("DropDownList") != null))));
        var linking = records.Where(e => e.Element("DropDownListLink") != null).ToList();
        Assert.Equal(2, linking.Count);   // the second State and Mode
        Assert.All(linking, e =>
        {
            var answers = records.Last(r => Desc(r) == Link(e));
            Assert.Contains("1:Busy", (string?)answers.Element("DropDownList") ?? "");
        });
        Assert.Single(records, r => ((string?)r.Element("DropDownList") ?? "").Contains("0:Red"));
    }

    [Fact]
    public void Rows_of_one_name_without_a_list_keep_it()
    {
        var targets = To(Int("A", 0x30));
        targets["0xA0100"] = new() { Int("A", 0x30) };
        Assert.Equal(new[] { "Owner ▸ A", "Owner ▸ A" },
            Names(Rows(Export(new[] { Pointer(), Pointer("Owner", 0x2D0, "0xA0100") }, targets, 1))));
    }

    [Fact]
    public void An_object_several_pointers_reach_is_collapsed_at_each()
    {
        var rows = Rows(Export(new[] { Pointer(), Pointer("Rival", 0x2D0) }, To(Int("A", 0x30), Int("B", 0x34)), 2, dedup: true));
        Assert.Equal(new[] { "Owner ▸ A", "Owner ▸ B", "Rival ▸ A", "Rival ▸ B" }, Names(rows));
    }

    [Theory]
    [InlineData(1, 1, false)]   // one row an item: nothing to tell apart
    [InlineData(2, 2, true)]
    [InlineData(1, 2, true)]    // an item with fewer fields than its neighbours still belongs to its own slot
    public void An_arrays_rows_take_their_items_colour(int fields, int max, bool colored)
    {
        var target = Enumerable.Range(0, fields).Select(i => Int($"F{i}", 0x30 + i * 4)).ToList();
        var after = Int("After", 0x100);
        var xml = Export(new[] { PointerArray("0xA0000", "0xA0100"), after },
            new() { ["0xA0000"] = target, ["0xA0100"] = target }, max, color: true);
        var rows = Rows(xml, "Items");
        Assert.Equal(2 * fields, rows.Count);
        Assert.Equal(Enumerable.Repeat(colored ? "FF8000" : null, fields).Concat(Enumerable.Repeat(colored ? "0000FF" : null, fields)),
            rows.Select(r => (string?)r.Element("Color")));
        Assert.Null(Rows(xml).Single(r => Desc(r) == "After").Element("Color"));
    }

    [Fact]
    public void An_item_that_keeps_its_folder_is_not_coloured()
    {
        var xml = Export(new[] { PointerArray("0xA0000") }, To(Int("A", 0x30), Int("B", 0x34), Int("C", 0x38)), 2, color: true);
        Assert.Equal(new[] { "[0]" }, Names(Rows(xml, "Items")));
        Assert.DoesNotContain("<Color>", xml);
    }

    [Fact]
    public void A_padded_slot_is_collapsed_as_its_items_are_and_coloured()
    {
        var xml = Export(new[] { PointerArray("0xA0000"), Int("After", 0x100) }, To(Int("A", 0x30), Enum("State", 0x34)), 2,
            color: true, pad: 4, dedup: true);
        var rows = Rows(xml, "Items");
        Assert.Equal(new[] { "+0|30", "+0|34", "+8|30", "+8|34", "+10|30", "+10|34", "+18|30", "+18|34" }, rows.Select(Where));
        Assert.Equal(new[] { "FF8000", "FF8000", "0000FF", "0000FF", "FF8000", "FF8000", "0000FF", "0000FF" },
            rows.Select(r => (string?)r.Element("Color")));
        Assert.Null(Rows(xml).Single(r => Desc(r) == "After").Element("Color"));
        Assert.Equal(Desc(rows[3]), Link(rows[5]));
        Assert.Equal(Desc(rows[3]), Link(rows[7]));
        Assert.StartsWith("[1] ▸ State", Desc(rows[3]));
        Assert.Contains("1:Busy", (string?)rows[3].Element("DropDownList") ?? "");   // the padded rows' own list
    }

    [Fact]
    public void The_size_guard_stops_inside_an_objects_rows()
    {
        var target = To(Enumerable.Range(0, 8).Select(i => Int($"F{i}", 0x30 + i * 4)).ToArray());
        using var scope = CeXmlExportService.OverrideEmitCharBudgetForTest(1500);
        var rows = Rows(Export(new[] { Pointer() }, target, 8));
        Assert.InRange(rows.Count, 1, 7);
        Assert.True(CeXmlExportService.LastExportTruncated);
    }

    [Fact]
    public void A_table_rooted_on_a_game_symbol_takes_the_count()
    {
        var crumbs = new List<BreadcrumbItem> { new() { Address = "0x1000", Label = "World" } };
        string[] Collapsed(int max) => XDocument.Parse(CeXmlExportService.GenerateAobWrappedXml("World", crumbs,
                new[] { Pointer() }, "48 8B 05 ?? ?? ?? ??", 3, 7, "Game.exe", resolvedInstances: To(Int("A", 0x30), Int("B", 0x34)),
                collapseLeafPointers: true, collapseLeafMaxFields: max))
            .Descendants("CheatEntry").Select(Desc).Where(d => d.Contains('▸')).ToArray();
        Assert.Empty(Collapsed(1));
        Assert.Equal(new[] { "Owner ▸ A", "Owner ▸ B" }, Collapsed(2));
    }

    // ----- The options ------------------------------------------------------------------------------------------------

    [Theory]
    [InlineData(false)]
    [InlineData(true)]
    public async Task Both_copies_collapse_by_the_options(bool wholeObject)
    {
        var dump = new StubDumpService();
        dump.RegisterStruct("0x1000", new InstanceWalkResult
        {
            Address = "0x1000", Name = "Obj_0", ClassName = "BP_Obj_C", ClassAddr = "0xC000", Fields = new() { Pointer() },
        });
        dump.RegisterStruct(Target, new InstanceWalkResult
        {
            Address = Target, Name = "Holder_0", ClassName = "UHolder", ClassAddr = "0xC100", Fields = new() { Int("A", 0x30), Int("B", 0x34) },
        });
        var platform = new MockPlatformService(Path.GetTempPath());
        var vm = new LiveWalkerViewModel(dump, new MockLoggingService(), platform) { CsxDrilldownDepth = 1 };
        await vm.NavigateToAddressCommand.ExecuteAsync("0x1000");
        vm.UpdateSelectedFields(vm.Fields.ToList());
        async Task<string[]> CopyAsync()
        {
            await (wholeObject ? vm.ExportCeXmlCommand : vm.ExportCeFieldXmlCommand).ExecuteAsync(null);
            return XDocument.Parse(platform.LastClipboard!).Descendants("CheatEntry").Select(Desc)
                .Where(d => d is "Owner" or "A" or "B" || d.Contains('▸')).ToArray();
        }
        vm.CollapseLeafPointers = true;
        Assert.Equal(new[] { "Owner", "A", "B" }, await CopyAsync());
        vm.CollapseLeafMaxFields = 2;
        Assert.Equal(new[] { "Owner ▸ A", "Owner ▸ B" }, await CopyAsync());
    }

    [Fact]
    public void Every_copy_passes_the_count()
    {
        // Read as text beside the behaviour test above: a copy rooted on a game symbol takes another generator call, which
        // needs a scanned GWorld.
        var root = new DirectoryInfo(System.AppContext.BaseDirectory);
        while (root is not null && !File.Exists(Path.Combine(root.FullName, "build.ps1"))) root = root.Parent;
        var src = File.ReadAllText(Path.Combine(root!.FullName, "ui", "UE5DumpUI", "ViewModels", "LiveWalkerViewModel.cs"));
        int Count(string s) => src.Split(s).Length - 1;
        Assert.True(Count("collapseLeafPointers: CollapseLeafPointers,") > 0);
        Assert.Equal(Count("collapseLeafPointers: CollapseLeafPointers,"), Count("collapseLeafMaxFields: CollapseLeafMaxFields,"));
    }

    [Fact]
    public void The_count_starts_at_one_persists_and_shows_in_the_switchs_name()
    {
        var dir = Path.Combine(Path.GetTempPath(), $"UE5DumpCollapse_{System.Guid.NewGuid():N}");
        Directory.CreateDirectory(dir);
        try
        {
            var platform = new MockPlatformService(dir);
            LiveWalkerViewModel Start(out MainWindowViewModel main)
            {
                main = new MainWindowViewModel(pipeClient: new MockPipeClient { IsConnected = false },
                    dump: new StubDumpService(), log: new MockLoggingService(), platform: platform,
                    experimentalGate: new ExperimentalGate(platform));
                main.InitializeOptionsPersistence(new UiOptionsStore(platform));
                return main.LiveWalker;
            }

            var walker = Start(out var window);
            Assert.Equal(1, walker.CollapseLeafMaxFields);
            Assert.Equal("Collapse single-leaf pointers", walker.CollapseLeafPointersLabel);

            var changed = new List<string?>();
            walker.PropertyChanged += (_, e) => changed.Add(e.PropertyName);
            walker.CollapseLeafMaxFieldsValue = 3;
            Assert.Equal(3, walker.CollapseLeafMaxFields);
            Assert.Contains("3", walker.CollapseLeafPointersLabel);
            Assert.Contains(nameof(walker.CollapseLeafPointersLabel), changed);

            changed.Clear();
            walker.CollapseLeafMaxFields = 4;   // as loading the options does: the box must follow
            Assert.Contains(nameof(walker.CollapseLeafMaxFieldsValue), changed);
            walker.CollapseLeafMaxFields = 3;

            changed.Clear();
            walker.CollapseLeafMaxFieldsValue = null;   // an emptied box: the count in force is painted again
            Assert.Equal(3, walker.CollapseLeafMaxFields);
            Assert.Contains(nameof(walker.CollapseLeafMaxFieldsValue), changed);
            walker.CollapseLeafMaxFieldsValue = 99;
            Assert.Equal(CeXmlExportService.CollapseLeafMaxFieldsMax, walker.CollapseLeafMaxFields);
            walker.CollapseLeafMaxFieldsValue = 3;

            window.FlushOptions();
            Assert.Equal(3, new UiOptionsStore(platform).Load().LiveWalker.CollapseLeafMaxFields);
            Assert.Equal(3, Start(out _).CollapseLeafMaxFields);

            // A count edited into the file: the name must not promise more than the export does.
            var file = new UiOptionsStore(platform).Load();
            foreach (var (written, used) in new[] { (99, 8), (0, 1) })
            {
                file.LiveWalker.CollapseLeafMaxFields = written;
                new UiOptionsStore(platform).Save(file);
                Assert.Equal(used, Start(out _).CollapseLeafMaxFields);
            }
        }
        finally { try { Directory.Delete(dir, recursive: true); } catch { /* best effort */ } }
    }
}
