using System.Text.Json.Nodes;
using UE5DumpUI.Helpers;
using UE5DumpUI.Models;
using UE5DumpUI.Services;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>walk_function_script's reply, and what the Script dialog makes of it. The dialog itself is driven by the
/// headless suite's FunctionScriptDialogTests.</summary>
public class FunctionScriptTests
{
    private static FunctionScriptLine Line(int at, string text, params int[] events)
        => new() { At = at, Text = text, Events = events };

    private static FunctionScriptResult Graph() => new()
    {
        FuncName = "ExecuteUbergraph_Door", OwnerClass = "Door_C", Method = "bytecode", Complete = true,
        Total = 4, ScriptBytes = 1234,
        Entries = [new() { At = 30, Name = "Tick" }, new() { At = 10, Name = "Open" }],
        Lines =
        [
            Line(0, "goto [EntryPoint]", 0, 1), Line(10, "self.Locked = false", 1),
            Line(30, "self.Angle = 1.0", 0), Line(50, "return", 0, 1),
        ],
    };

    [Fact]
    public async Task The_reply_is_read_whole()
    {
        var pipe = new MockPipeClient();
        JsonObject? sent = null;
        pipe.SetHandler(req =>
        {
            sent = req;
            return (JsonObject)JsonNode.Parse("""
                {"ok":true,"query_addr":"0x10","func_name":"Hit","owner_class":"Enemy_C","method":"bytecode",
                 "script_bytes":90,"complete":false,"stop":"unknown byte 0xEE at 0x0020","stop_at":32,"odd_jumps":2,
                 "total":7,"inlined":4,"first":3,"truncated":true,"entries":[{"at":5,"name":"Tick"}],
                 "lines":[{"at":5,"op":"JumpIfNot","text":"if not (x) goto 0014","target":20,
                           "calls":[{"name":"A","func_addr":"0xAA","entry":12},{"name":"B"}],"events":[0]},
                          {"at":9,"statement":29,"op":"Return","text":"return"}]}
                """)!;
        });
        var r = await new DumpService(pipe, new MockLoggingService(), UE5DumpUI.Core.IdentityCodePage.Instance)
            .WalkFunctionScriptAsync("0x10", 3, 2, true, TestContext.Current.CancellationToken);

        Assert.Equal(("walk_function_script", "0x10", 3, 2), ((string)sent!["cmd"]!, (string)sent["func_addr"]!,
            (int)sent["first"]!, (int)sent["limit"]!));
        Assert.True((bool)sent["inline_temps"]!);
        Assert.Equal(4, r.Inlined);
        Assert.Equal(("Hit", "Enemy_C", "bytecode", 90), (r.FuncName, r.OwnerClass, r.Method, r.ScriptBytes));
        Assert.Equal((false, "unknown byte 0xEE at 0x0020", 2, 7, 3, true),
            (r.Complete, r.Stop, r.OddJumps, r.Total, r.First, r.Truncated));
        Assert.Equal((5, "Tick"), (r.Entries.Single().At, r.Entries.Single().Name));
        Assert.Equal((5, "JumpIfNot", "if not (x) goto 0014", 20),
            (r.Lines[0].At, r.Lines[0].Op, r.Lines[0].Text, r.Lines[0].Target));
        Assert.Equal([("A", "0xAA", 12), ("B", "", null)],
            r.Lines[0].Calls.Select(c => (c.Name, c.FuncAddress, c.Entry)));
        Assert.Equal([0], r.Lines[0].Events);
        Assert.Null(r.Lines[1].Target);
        Assert.Equal([null, 29], r.Lines.Select(l => l.Statement));
        Assert.Empty(r.Lines[1].Calls);
        Assert.Empty(r.Lines[1].Events);
    }

    /// <summary>0x30, a temporary, was written into the line at 0x60, past 0x40; a jump leads to 0x50, which went into that
    /// line as well.</summary>
    [Theory]
    [InlineData(0x60, "c")]   // the statement itself
    [InlineData(0x50, "c")]   // what leads to it
    [InlineData(0x30, "b")]   // one with no line: the next
    [InlineData(0x40, "b")]
    [InlineData(0x99, "c")]   // past the last
    public void With_statements_inlined_an_offset_finds_its_line_or_the_next(int at, string text)
    {
        var script = new FunctionScriptResult { Inlined = 2, Lines = [Line(0, "a"), Line(0x40, "b"), new() { At = 0x50, Statement = 0x60, Text = "c" }] };
        Assert.Equal(text, FunctionScriptListing.RowAt(FunctionScriptListing.Rows(script), at, inlined: true)!.Text);
    }

    [Fact]
    public void The_status_counts_the_statements_that_are_written_into_others()
        => Assert.Equal(
            "8 statement(s), 90 bytes of bytecode. 3 of them set a temporary and are written where it is used.",
            FunctionScriptListing.Status(new FunctionScriptResult
                { Method = "bytecode", Complete = true, Total = 5, Inlined = 3, ScriptBytes = 90 }).Text);

    [Fact]
    public void A_label_stands_in_front_of_each_events_first_statement()
        => Assert.Equal(
            ["0000 goto [EntryPoint] <Tick, Open>", "000A ▶ Open <Open>", "000A self.Locked = false <Open>",
             "001E ▶ Tick <Tick>", "001E self.Angle = 1.0 <Tick>", "0032 return <Tick, Open>"],
            FunctionScriptListing.Rows(Graph()).Select(r => $"{r.AtText} {r.Text} <{r.Events}>"));

    /// <summary>A decoder that stopped early has not reached every event: its label still shows that the event
    /// exists.</summary>
    [Fact]
    public void An_event_past_the_last_statement_keeps_its_label()
    {
        var script = Graph();
        script.Lines.RemoveRange(1, 3);
        Assert.Equal(["goto [EntryPoint]", "▶ Open", "▶ Tick"], FunctionScriptListing.Rows(script).Select(r => r.Text));
    }

    [Theory]
    [InlineData("open", "000A 000A 0000 0032")]   // what the event Open runs, and its label
    [InlineData("self open", "000A")]             // AND, each word in any column
    [InlineData("001E", "001E 001E")]
    [InlineData("  ", "0000 000A 000A 001E 001E 0032")]
    [InlineData("nothing", "")]
    public void The_filter_wants_every_keyword(string filter, string offsets)
        => Assert.Equal(offsets.Split(' ', StringSplitOptions.RemoveEmptyEntries).Order(),
            FunctionScriptListing.Filter(FunctionScriptListing.Rows(Graph()), filter).Select(r => r.AtText).Order());

    [Theory]
    [InlineData(10, "self.Locked = false")]   // the statement, not the label at the same offset
    [InlineData(12, "self.Locked = false")]   // inside it
    [InlineData(999, "return")]
    public void An_offset_finds_its_statement(int at, string text)
        => Assert.Equal(text, FunctionScriptListing.RowAt(FunctionScriptListing.Rows(Graph()), at)!.Text);

    [Theory]
    [InlineData("Health", "Health")]
    [InlineData("Slots[].Stats.Health", "Health")]
    public void A_field_is_looked_for_by_its_own_name(string field, string filter)
        => Assert.Equal(filter, FunctionScriptListing.FieldFilter(field));

    [Fact]
    public void No_statement_is_found_in_an_empty_listing() => Assert.Null(FunctionScriptListing.RowAt([], 0));

    [Theory]
    [InlineData("bytecode", true, 0, "4 statement(s), 1,234 bytes of bytecode, 2 event(s).", false)]
    [InlineData("bytecode", false, 0, "Not the whole function: unknown byte 0xEE at 0x0020.", true)]
    [InlineData("bytecode", false, 0, "an event's name does not filter it", true)]
    [InlineData("bytecode", false, 3, "Not the whole function", true)]
    [InlineData("bytecode", true, 3, "3 jump(s) lead to no statement", true)]
    [InlineData("native", false, 0, "native (C++) function", false)]
    [InlineData("blueprint_no_script", false, 0, "no body", false)]
    [InlineData("bytecode_unreadable", false, 0, "could not be read from memory", true)]
    [InlineData("none", false, 0, "flags could not be read", true)]
    [InlineData("something newer", false, 0, "flags could not be read", true)]
    public void The_status_says_how_far_the_listing_can_be_trusted(
        string method, bool complete, int oddJumps, string says, bool warning)
    {
        var g = Graph();
        var (text, isWarning) = FunctionScriptListing.Status(new FunctionScriptResult
        {
            Method = method, Complete = complete, OddJumps = oddJumps, Stop = "unknown byte 0xEE at 0x0020",
            Total = g.Total, ScriptBytes = g.ScriptBytes, Entries = g.Entries,
        });
        Assert.Contains(says, text, StringComparison.Ordinal);
        Assert.Equal(warning, isWarning);
    }

    [Fact]
    public void The_copied_text_carries_the_status()
        => Assert.Equal("// Door_C.Open @ 0x10\n// 1 statement(s)\n0032  return\n",
            FunctionScriptListing.ToText("Door_C.Open @ 0x10", "1 statement(s)",
                FunctionScriptListing.Rows(Graph()).TakeLast(1).ToList()));

    [Fact]
    public async Task A_property_reply_says_whether_its_script_was_decoded()
    {
        var pipe = new MockPipeClient();
        var ct = TestContext.Current.CancellationToken;
        pipe.SetHandler(_ => new JsonObject { ["ok"] = true, ["method"] = "bytecode", ["decoded"] = true });
        Assert.True((await new DumpService(pipe, new MockLoggingService(), UE5DumpUI.Core.IdentityCodePage.Instance).WalkFunctionPropsAsync("0x1", ct)).Decoded);
        pipe.SetHandler(_ => new JsonObject { ["ok"] = true, ["method"] = "bytecode" });   // an older DLL
        Assert.False((await new DumpService(pipe, new MockLoggingService(), UE5DumpUI.Core.IdentityCodePage.Instance).WalkFunctionPropsAsync("0x1", ct)).Decoded);
    }
}
