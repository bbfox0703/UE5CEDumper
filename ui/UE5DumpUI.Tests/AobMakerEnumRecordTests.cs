using System.IO.Pipes;
using System.Text;
using System.Text.Json;
using System.Text.Json.Nodes;
using UE5DumpUI.Helpers;
using UE5DumpUI.Models;
using UE5DumpUI.Services;
using UE5DumpUI.ViewModels;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// [AOBM-PLUSCE-DROPDOWN] +CE on an enum field: the record in Cheat Engine shows the enumerator's name and offers the
/// others to pick from. Real view models and the real bridge over a stand-in plugin, so what is checked is what the
/// plugin is asked for. A plugin that does not list <c>bulk.dropDown</c> would build the record without the list and
/// still answer success, so it has to get the plain number, and the user has to be told.
/// </summary>
public class AobMakerEnumRecordTests : IDisposable
{
    private static readonly string[] Current =
        { "bulk.plainGroupHeader", "bulk.binaryBits", "bulk.customType", "bulk.options", "bulk.dropDown" };
    private static readonly string[] BeforeLists = { "bulk.plainGroupHeader", "bulk.binaryBits", "bulk.offsetText" };

    private readonly string _dir = Path.Combine(Path.GetTempPath(), $"UE5DumpEnumCe_{Guid.NewGuid():N}");
    private readonly MockLoggingService _log = new();

    public AobMakerEnumRecordTests() => Directory.CreateDirectory(_dir);

    public void Dispose()
    {
        try { Directory.Delete(_dir, recursive: true); } catch { /* best effort */ }
    }

    private static List<EnumEntryValue> Entries(params (long Value, string Name)[] e)
        => e.Select(x => new EnumEntryValue { Value = x.Value, Name = x.Name }).ToList();

    private static LiveFieldValue Enum(int size = 1, string type = "EnumProperty", List<EnumEntryValue>? entries = null)
        => new()
        {
            Name = "State", TypeName = type, Offset = 0x70, Size = size, FieldAddress = "0x7FF600001470",
            EnumAddr = "0x1230", EnumName = "EState::Run", EnumValue = 1,
            EnumEntries = entries ?? Entries((0, "EState::Idle"), (1, "EState::Run"), (4, "EState::Dead")),
        };

    private LiveWalkerViewModel Walker(FakeCe ce, StubDumpService? dump = null)
    {
        var vm = new LiveWalkerViewModel(dump ?? new StubDumpService(), _log, new MockPlatformService(_dir), ce.Bridge());
        vm.ApplyAobMakerProbe(true);
        return vm;
    }

    private static string[] Lines(FakeCe.Record r)
    {
        Assert.NotNull(r.DropDown);
        return r.DropDown.Split('\n').Select(l => l.TrimEnd('\r')).ToArray();
    }

    /// <summary>The elements the array view reads for itself when it is opened.</summary>
    private sealed class TwoStates : StubDumpService
    {
        public override Task<ArrayElementsResult> ReadArrayElementsAsync(string addr, int fieldOffset, string innerAddr,
            string innerType, int elemSize, int offset = 0, int limit = 64, CancellationToken ct = default)
            => Task.FromResult(new ArrayElementsResult
            {
                TotalCount = 2, ReadCount = 2, InnerType = innerType, ElemSize = elemSize,
                Elements = new List<ArrayElementValue>
                {
                    new() { Index = 0, Value = "0", Hex = "00", EnumName = "EState::Idle" },
                    new() { Index = 1, Value = "1", Hex = "01", EnumName = "EState::Run", RawIntValue = 1 },
                },
            });
    }

    [Theory]
    [InlineData("EnumProperty", 1, "Byte")]
    [InlineData("EnumProperty", 2, "2 Bytes")]
    [InlineData("EnumProperty", 4, "4 Bytes")]
    [InlineData("EnumProperty", 8, "8 Bytes")]
    [InlineData("ByteProperty", 1, "Byte")]   // TEnumAsByte
    public async Task An_enum_field_arrives_with_its_names_at_its_own_width(string type, int size, string ceType)
    {
        await using var ce = new FakeCe(Current);
        var vm = Walker(ce);

        await vm.AddFieldToCeCommand.ExecuteAsync(Enum(size, type));

        var r = Assert.Single(ce.Records);
        Assert.Equal(new[] { "0:EState::Idle", "1:EState::Run", "4:EState::Dead" }, Lines(r));
        Assert.True(r.DisplayAsItem);       // the value column shows the name, not only the list
        Assert.Equal(ceType, r.Type);
        Assert.Equal("7FF600001470", r.Address);
        Assert.Equal(PackedLayoutNotice.RecordNamePrefix + "State", r.Description);
        Assert.False(r.Hex);                // the list is matched against the decimal value
        Assert.False(r.Signed);
        Assert.Equal("Added to CE: State", vm.StatusText);
    }

    [Fact]
    public async Task Any_value_can_still_be_typed()
    {
        await using var ce = new FakeCe(Current);
        await Walker(ce).AddFieldToCeCommand.ExecuteAsync(Enum());
        // A flags enum holds sums no entry names; "read only" would lock them out.
        Assert.False(Assert.Single(ce.Records).ReadOnly);
    }

    [Fact]
    public async Task Instance_Finder_sends_the_names_too()
    {
        await using var ce = new FakeCe(Current);
        var status = new AobMakerStatus(ce.Bridge());
        status.Apply(true);
        var vm = new InstanceFinderViewModel(new StubDumpService(), _log, new MockPlatformService(_dir), status);

        await vm.AddFieldToCeCommand.ExecuteAsync(Enum());

        Assert.Equal(3, Lines(Assert.Single(ce.Records)).Length);
    }

    [Fact]
    public async Task The_flat_batch_sends_the_names_too()
    {
        await using var ce = new FakeCe(Current);
        var vm = Walker(ce);
        vm.SelectedField = Enum();

        await vm.PushCeFieldToCeCommand.ExecuteAsync(null);

        Assert.Equal(3, Lines(Assert.Single(ce.Records)).Length);
        Assert.Equal("Added to CE: 1 record(s)", vm.StatusText);
    }

    [Fact]
    public async Task An_element_of_an_enum_array_has_the_names_of_the_array()
    {
        await using var ce = new FakeCe(Current);
        var states = States(withNames: true);
        await OpenAndAddSecond(ce, shown: states, live: states);

        var r = Assert.Single(ce.Records);
        Assert.Equal("5001", r.Address);
        Assert.Equal(new[] { "0:EState::Idle", "1:EState::Run" }, Lines(r));
    }

    [Fact]
    public async Task An_array_that_was_empty_when_the_object_was_opened_gets_the_names_too()
    {
        await using var ce = new FakeCe(Current);
        // The DLL sends an array's enum only with elements in it, so the row of the first walk has none; the row stays
        // and takes what later walks of the same object say.
        await OpenAndAddSecond(ce, shown: States(withNames: false), live: States(withNames: true));

        Assert.Equal(new[] { "0:EState::Idle", "1:EState::Run" }, Lines(Assert.Single(ce.Records)));
    }

    [Fact]
    public void A_refresh_brings_the_names_a_row_lacked_and_never_takes_them_away()
    {
        var without = new LiveFieldValue { Name = "State", TypeName = "EnumProperty", Size = 1 };
        var row = new LiveFieldValue { Name = "State", TypeName = "EnumProperty", Size = 1 };
        row.CopyLiveValuesFrom(Enum());
        Assert.Equal(3, row.EnumEntries?.Count);
        Assert.Equal("0x1230", row.EnumAddr);
        row.CopyLiveValuesFrom(without);
        Assert.Equal(3, row.EnumEntries?.Count);
        Assert.Equal("0x1230", row.EnumAddr);

        var array = States(withNames: false);
        array.CopyLiveValuesFrom(States(withNames: true));
        array.CopyLiveValuesFrom(States(withNames: false));   // emptied again
        Assert.Equal(2, array.ArrayEnumEntries?.Count);
        Assert.Equal("0x1230", array.ArrayEnumAddr);
    }

    private static LiveFieldValue States(bool withNames) => new()
    {
        Name = "States", TypeName = "ArrayProperty", Offset = 0x80, Size = 16, FieldAddress = "0x7FF600001480",
        ArrayCount = 2, ArrayInnerType = "EnumProperty", ArrayElemSize = 1, ArrayDataAddr = "0x5000",
        ArrayInnerAddr = "0x1240", ArrayEnumAddr = withNames ? "0x1230" : "",
        ArrayEnumEntries = withNames ? Entries((0, "EState::Idle"), (1, "EState::Run")) : null,
    };

    /// <summary>Open the array from its row, which is read again on the way, and +CE its second element.</summary>
    private async Task OpenAndAddSecond(FakeCe ce, LiveFieldValue shown, LiveFieldValue live)
    {
        var dump = new TwoStates();
        dump.RegisterStruct("0x10000000", new InstanceWalkResult
            { Address = "0x10000000", Fields = new List<LiveFieldValue> { live } });
        var vm = Walker(ce, dump);
        vm.CurrentAddress = "0x10000000";
        await vm.NavigateToContainerCommand.ExecuteAsync(shown);
        Assert.Equal(2, vm.Fields.Count);
        await vm.AddFieldToCeCommand.ExecuteAsync(vm.Fields[1]);
    }

    [Theory]
    [InlineData(1, "255")]
    [InlineData(2, "65535")]
    [InlineData(4, "4294967295")]
    [InlineData(8, "18446744073709551615")]
    public async Task A_negative_enumerator_is_listed_as_the_number_the_record_shows(int size, string shown)
    {
        await using var ce = new FakeCe(Current);
        await Walker(ce).AddFieldToCeCommand.ExecuteAsync(Enum(size, entries: Entries((-1, "E::None"), (0, "E::A"))));
        // The record is unsigned, and Cheat Engine finds a name by comparing the text of the value: "-1" never matches.
        Assert.Equal(new[] { shown + ":E::None", "0:E::A" }, Lines(Assert.Single(ce.Records)));
    }

    [Fact]
    public async Task An_enumerator_too_big_for_the_field_is_not_offered()
    {
        await using var ce = new FakeCe(Current);
        await Walker(ce).AddFieldToCeCommand.ExecuteAsync(Enum(1, entries: Entries((0, "E::A"), (255, "E::None"), (256, "E::E_MAX"), (-129, "E::Low"))));
        // A byte never shows 256, and picking it would write 0, which is E::A.
        Assert.Equal(new[] { "0:E::A", "255:E::None" }, Lines(Assert.Single(ce.Records)));
    }

    [Fact]
    public async Task A_name_cannot_add_a_line_or_break_the_saved_table()
    {
        await using var ce = new FakeCe(Current);
        await Walker(ce).AddFieldToCeCommand.ExecuteAsync(
            Enum(entries: Entries((0, "A\r\n9:Forged"), (1, "Bow & \u0001Arrow"))));
        // Not XML-escaped: this is the text itself, and Cheat Engine escapes it when it saves.
        Assert.Equal(new[] { "0:A 9:Forged", "1:Bow & \\u0001Arrow" }, Lines(Assert.Single(ce.Records)));
    }

    [Fact]
    public async Task A_list_over_the_DropDown_Limit_is_left_out_as_the_exports_leave_it_out()
    {
        await using var ce = new FakeCe(Current);
        var vm = Walker(ce);
        vm.DropDownLimit = 2;

        await vm.AddFieldToCeCommand.ExecuteAsync(Enum());
        vm.DropDownLimit = 3;
        await vm.AddFieldToCeCommand.ExecuteAsync(Enum());

        Assert.Equal(2, ce.Records.Count);
        Assert.Null(ce.Records[0].DropDown);
        Assert.NotNull(ce.Records[1].DropDown);
    }

    [Theory]
    [InlineData(false)]   // the record tree, without lists (AOBMaker builds 155 to 200)
    [InlineData(true)]    // no record tree at all
    public async Task A_plugin_without_lists_gets_the_number_and_the_status_says_so(bool noTree)
    {
        await using var ce = new FakeCe(noTree ? null : BeforeLists);
        var vm = Walker(ce);

        await vm.AddFieldToCeCommand.ExecuteAsync(Enum(4));

        var r = Assert.Single(ce.Records);
        Assert.Equal("CreateMemoryRecord:2", r.Type);
        Assert.StartsWith("Added to CE: State — ", vm.StatusText);
        Assert.Contains("v20261227", vm.StatusText);
        Assert.Equal(ce.Begun, ce.Ended);   // no batch is left open in the plugin
    }

    [Fact]
    public async Task The_flat_batch_counts_the_enums_that_went_as_numbers()
    {
        await using var ce = new FakeCe(BeforeLists);
        var vm = Walker(ce);
        vm.SelectedField = Enum();

        await vm.PushCeFieldToCeCommand.ExecuteAsync(null);

        Assert.StartsWith("Added to CE: 1 record(s) — 1 of them", vm.StatusText);
        Assert.Contains("number", vm.StatusText);
    }

    [Fact]
    public async Task A_byte_and_an_enum_without_names_stay_as_they_were()
    {
        await using var ce = new FakeCe(Current);
        var vm = Walker(ce);

        await vm.AddFieldToCeCommand.ExecuteAsync(new LiveFieldValue
            { Name = "Level", TypeName = "ByteProperty", Size = 1, FieldAddress = "0x7000" });
        await vm.AddFieldToCeCommand.ExecuteAsync(new LiveFieldValue
            { Name = "Mode", TypeName = "EnumProperty", Size = 1, FieldAddress = "0x7001", EnumAddr = "0x1230" });

        Assert.Equal(new[] { "CreateMemoryRecord:0", "CreateMemoryRecord:0" }, ce.Records.Select(r => r.Type));
        Assert.Equal(0, ce.Begun);
        Assert.Equal("Added to CE: Mode", vm.StatusText);
    }

    /// <summary>
    /// The plugin's side of the pipe, one request per connection. It lists the features it is given (null: a plugin
    /// from before the record tree), and like the real one it builds a node without the members it does not know and
    /// answers success.
    /// </summary>
    private sealed class FakeCe : IAsyncDisposable
    {
        internal sealed record Record(string Description, string Address, string Type, bool Hex, bool Signed,
                                      string? DropDown, bool DisplayAsItem, bool ReadOnly);

        private const int Instances = 3;
        private readonly string _pipe = $"UE5DumpEnumTest_{Guid.NewGuid():N}";
        private readonly string[]? _features;
        private readonly CancellationTokenSource _stop = new();
        private readonly Task _serving;

        public List<Record> Records { get; } = new();
        public int Begun { get; private set; }
        public int Ended { get; private set; }

        public FakeCe(string[]? features)
        {
            _features = features;
            _serving = Task.WhenAll(Enumerable.Range(0, Instances).Select(_ => Task.Run(ServeAsync)));
        }

        public AobMakerBridgeService Bridge() => new(new MockLoggingService(), _pipe, 5000, _ => true);

        private static string Text(JsonElement e, string name) => e.TryGetProperty(name, out var v) ? v.GetString() ?? "" : "";
        private static bool Flag(JsonElement e, string name)
            => e.TryGetProperty(name, out var v) && v.ValueKind == JsonValueKind.True;

        private JsonObject Answer(JsonElement q)
        {
            switch (Text(q, "type"))
            {
                case "CreateMemoryRecord":
                    Records.Add(new Record(Text(q, "description"), Text(q, "address"),
                        "CreateMemoryRecord:" + q.GetProperty("valueType").GetInt32(), Flag(q, "showAsHex"),
                        Flag(q, "isSigned"), null, false, false));
                    return new JsonObject { ["type"] = "CreateMemoryRecordResult", ["success"] = true };
                case "CreateRecordTreeBegin" when _features != null:
                    Begun++;
                    return new JsonObject
                    {
                        ["type"] = "CreateRecordTreeBeginResult", ["success"] = true, ["batchId"] = "batch_1",
                        ["features"] = new JsonArray(_features.Select(f => (JsonNode)f).ToArray()),
                    };
                case "CreateRecordTreeChunk" when _features != null:
                    int made = 0;
                    bool lists = _features.Contains("bulk.dropDown");
                    foreach (var n in q.GetProperty("nodes").EnumerateArray())
                    {
                        Records.Add(new Record(Text(n, "desc"), Text(n, "addr"), Text(n, "type"), Flag(n, "hex"),
                            Flag(n, "signed"), lists && n.TryGetProperty("dropDown", out var d) ? d.GetString() : null,
                            lists && Flag(n, "dropDownDisplayAsItem"), lists && Flag(n, "dropDownReadOnly")));
                        made++;
                    }
                    return new JsonObject
                        { ["type"] = "CreateRecordTreeChunkResult", ["success"] = true, ["created"] = made };
                case "CreateRecordTreeEnd" when _features != null:
                    Ended++;
                    return new JsonObject { ["type"] = "CreateRecordTreeEndResult", ["success"] = true };
                default:
                    return new JsonObject { ["type"] = "Error", ["success"] = false, ["message"] = "Unknown type" };
            }
        }

        private async Task ServeAsync()
        {
            var ct = _stop.Token;
            while (!ct.IsCancellationRequested)
            {
                using var server = new NamedPipeServerStream(_pipe, PipeDirection.InOut, Instances,
                                                             PipeTransmissionMode.Byte, PipeOptions.Asynchronous);
                try
                {
                    await server.WaitForConnectionAsync(ct);
                    var len = new byte[4];
                    await server.ReadExactlyAsync(len, ct);
                    var body = new byte[BitConverter.ToUInt32(len, 0)];
                    await server.ReadExactlyAsync(body, ct);
                    using var doc = JsonDocument.Parse(body);
                    var payload = Encoding.UTF8.GetBytes(Answer(doc.RootElement).ToJsonString());
                    await server.WriteAsync(BitConverter.GetBytes((uint)payload.Length), ct);
                    await server.WriteAsync(payload, ct);
                    await server.FlushAsync(ct);
                    server.WaitForPipeDrain();
                }
                catch (IOException) { /* a client that connects and leaves without asking */ }
            }
        }

        public async ValueTask DisposeAsync()
        {
            await _stop.CancelAsync();
            try { await _serving; } catch (OperationCanceledException) { }
            _stop.Dispose();
        }
    }
}
