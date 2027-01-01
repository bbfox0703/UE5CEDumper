using System.Reflection;
using Avalonia.Controls;
using Avalonia.Threading;
using Avalonia.VisualTree;
using UE5DumpUI.Core;
using UE5DumpUI.Helpers;
using UE5DumpUI.Models;
using UE5DumpUI.Views;
using Xunit;

namespace UE5DumpUI.HeadlessTests;

/// <summary>The Script dialog on real controls: every page shown, a jump followed, a called function opened at the event
/// it starts, and Back to the statement it was opened from.</summary>
public class FunctionScriptDialogTests
{
    /// <summary>"0xA" calls into the event graph "0xB"; "0xB" comes in two pages.</summary>
    public class Scripts : DispatchProxy
    {
        public List<(string Addr, int First)> Asked { get; } = new();
        public List<bool> Inlined { get; } = new();

        /// <summary>When set, a reply waits for it.</summary>
        public TaskCompletionSource? Hold { get; set; }

        protected override object? Invoke(MethodInfo? method, object?[]? args)
        {
            if (method!.Name == nameof(IDumpService.WalkFunctionPropsAsync))
                return Task.FromException<FunctionPropRefsResult>(new InvalidOperationException("pipe closed"));
            if (method.Name != nameof(IDumpService.WalkFunctionScriptAsync)) throw new NotSupportedException(method.Name);
            var (addr, first) = ((string)args![0]!, (int)args[1]!);
            Asked.Add((addr, first));
            Inlined.Add((bool)args[3]!);
            var reply = Reply(addr, first, Inlined[^1]);
            return Hold == null ? Task.FromResult(reply) : Later(Hold.Task, reply);
        }

        private static async Task<FunctionScriptResult> Later(Task hold, FunctionScriptResult reply)
        {
            await hold;
            return reply;
        }

        private static FunctionScriptResult Reply(string addr, int first, bool inline) => addr switch
            {
                "0xA" => Script("Open", first, 100, [],
                    new() { At = 0, Text = "if not (self.Locked) goto 0009", Target = 9 },
                    new() { At = 5, Text = "ExecuteUbergraph_Door(40)",
                            Calls = [new() { Name = "ExecuteUbergraph_Door", FuncAddress = "0xB", Entry = 40 }] },
                    new() { At = 9, Text = "self.Knock()", Calls = [new() { Name = "Knock" }] }),
                "0xB" => Script("ExecuteUbergraph_Door", first, 2, [new() { At = 40, Name = "Open" }],
                    new() { At = 0, Text = "goto [EntryPoint]" }, new() { At = 20, Text = "return" },
                    new() { At = 40, Text = "self.Angle = 90.0", Events = [0] }),
                "0xF" => Script("Long", first, 1000, [], Enumerable.Range(0, 200).Select(i => new FunctionScriptLine
                    { At = i, Text = i == 0 ? "goto 00C7" : $"self.Field{i} = {i}", Target = i == 0 ? 199 : null }).ToArray()),
                "0xD" => Script("Child", first, 100, [],
                    new FunctionScriptLine { Text = "Parent.AddScore(5)",
                            Calls = [new() { Name = "AddScore", FuncAddress = "0xA", Entry = 5 }] }),
                "0xE" => new FunctionScriptResult { Method = "bytecode", Stop = "unknown byte 0xEE at 0x0009", Total = 1,
                    Entries = [new() { At = 9, Name = "Tick" }], Lines = [new() { Text = "return" }] },
                "0xC1" when inline => new FunctionScriptResult { Method = "bytecode", Complete = true, Total = 2, Inlined = 1,
                    Lines = [new() { At = 0x30, Statement = 0x60, Text = "SetText(GetName())",
                                     Calls = [new() { Name = "SetText", FuncAddress = "0xA" }] }, new() { At = 0x70, Text = "return" }] },
                "0xC1" => Script("Show", first, 100, [], new() { At = 0x30, Text = "T = GetName()" },
                    new() { At = 0x60, Text = "SetText(T)" }, new() { At = 0x70, Text = "return" }),
                _ => new FunctionScriptResult { Method = "native" },
            };

        private static FunctionScriptResult Script(
            string name, int first, int page, List<FunctionScriptEntry> entries, params FunctionScriptLine[] lines) => new()
        {
            FuncName = name, OwnerClass = "Door_C", Method = "bytecode", Complete = true, Total = lines.Length,
            ScriptBytes = 64, First = first, Truncated = first + page < lines.Length, Entries = entries,
            Lines = lines.Skip(first).Take(page).ToList(),
        };
    }

    private sealed class Driver
    {
        public Scripts Dump { get; }
        private readonly FunctionScriptDialog _w;

        public Driver(string addr, string filter = "")
        {
            LiveFuncsLayout.LoadAppResources();
            var dump = DispatchProxy.Create<IDumpService, Scripts>();
            Dump = (Scripts)(object)dump;
            _w = new FunctionScriptDialog("Open", addr, dump, new ExperimentalCheckboxTests.BlankPlatform(), filter);
            _w.Show();
            Dispatcher.UIThread.RunJobs();
        }

        private T Only<T>() where T : Control => _w.GetVisualDescendants().OfType<T>().First();
        public DataGrid Grid => Only<DataGrid>();
        public AutoCompleteBox Filter => Only<AutoCompleteBox>();
        public FunctionScriptRow? Selected => Grid.SelectedItem as FunctionScriptRow;
        public string[] Rows => Grid.ItemsSource!.Cast<FunctionScriptRow>().Select(r => r.Text).ToArray();
        public string Detail => _w.GetVisualDescendants().OfType<TextBox>().First(t => t.IsReadOnly).Text ?? "";
        public bool Says(string text) => _w.GetVisualDescendants().OfType<TextBlock>()
            .Any(t => t.Text?.Contains(text, StringComparison.Ordinal) == true);

        public string[] InView() => Grid.GetVisualDescendants().OfType<DataGridRow>()
            .Where(r => r.IsVisible && Avalonia.VisualExtensions.TranslatePoint(r, new Avalonia.Point(0, 0), Grid) is { } p
                        && p.Y >= 0 && p.Y + r.Bounds.Height <= Grid.Bounds.Height)
            .Select(r => ((FunctionScriptRow)r.DataContext!).Text).ToArray();

        private Button Button(string key) => _w.GetVisualDescendants().OfType<Button>()
            .Single(b => b.Content as string == LiveFuncsLayout.Res(key));
        public bool Can(string key) => Button(key).IsEnabled;

        public void Click(string key)
        {
            Assert.True(Can(key), key + " is off");
            Button(key).RaiseEvent(new Avalonia.Interactivity.RoutedEventArgs(Avalonia.Controls.Button.ClickEvent));
            Dispatcher.UIThread.RunJobs();
        }

        public void Select(int row)
        {
            Grid.SelectedIndex = row;
            Dispatcher.UIThread.RunJobs();
        }

        public CheckBox InlineTemps => Only<CheckBox>();
        public void Close() => _w.Close();
    }

    [Fact]
    public Task A_called_event_opens_at_its_start_and_back_returns_to_the_call() => Headless.Run(() =>
    {
        var d = new Driver("0xA");
        Assert.Equal(3, d.Rows.Length);
        Assert.False(d.Can("str.Script.Back"));
        Assert.False(d.Can("str.Script.OpenCall"));   // nothing selected

        d.Select(1);
        Assert.Equal("ExecuteUbergraph_Door(40)", d.Detail);
        d.Click("str.Script.OpenCall");
        Assert.Equal(["goto [EntryPoint]", "return", "▶ Open", "self.Angle = 90.0"], d.Rows);   // both pages
        Assert.Equal([("0xA", 0), ("0xB", 0), ("0xB", 2)], d.Dump.Asked);
        Assert.Equal("self.Angle = 90.0", d.Selected?.Text);
        Assert.True(d.Says("Door_C.ExecuteUbergraph_Door"));
        Assert.True(d.Says("1 event(s)"));

        d.Click("str.Script.Back");
        Assert.Equal("ExecuteUbergraph_Door(40)", d.Selected?.Text);
        Assert.False(d.Can("str.Script.Back"));
        d.Close();
    });

    [Fact]
    public Task A_jump_selects_its_target_and_clears_a_filter_that_hides_it() => Headless.Run(() =>
    {
        var d = new Driver("0xA", "locked");
        Assert.Equal(["if not (self.Locked) goto 0009"], d.Rows);
        d.Select(0);
        d.Click("str.Script.Jump");
        Assert.Equal("self.Knock()", d.Selected?.Text);
        Assert.Equal("", d.Filter.Text ?? "");
        Assert.Equal(3, d.Rows.Length);
        Assert.False(d.Can("str.Script.Jump"));
        Assert.False(d.Can("str.Script.OpenCall"));   // a call by name: no one function to open
        d.Close();
    });

    [Fact]
    public Task A_jump_brings_its_target_into_view() => Headless.Run(() =>
    {
        var d = new Driver("0xF");
        Assert.DoesNotContain("self.Field199 = 199", d.InView());
        d.Select(0);
        d.Click("str.Script.Jump");
        Assert.Equal("self.Field199 = 199", d.Selected?.Text);
        Assert.Contains("self.Field199 = 199", d.InView());
        d.Close();
    });

    [Fact]
    public Task The_temporaries_switch_reads_again_keeps_the_place_and_is_remembered() => Headless.Run(() =>
    {
        var d = new Driver("0xA");
        d.Select(2);
        Assert.Equal([true], d.Dump.Inlined);
        d.InlineTemps.IsChecked = false;
        Dispatcher.UIThread.RunJobs();
        Assert.Equal([true, false], d.Dump.Inlined);
        Assert.Equal("self.Knock()", d.Selected?.Text);
        d.Close();

        d = new Driver("0xB");
        Assert.Equal([false, false], d.Dump.Inlined);   // both pages
        d.InlineTemps.IsChecked = true;                 // as the other tests expect it
        Dispatcher.UIThread.RunJobs();
        d.Close();
    });

    /// <summary>A line that other statements were written into starts at the first of them. The selection is the statement
    /// itself.</summary>
    [Fact]
    public Task The_switch_keeps_the_statement_that_others_were_written_into() => Headless.Run(() =>
    {
        var d = new Driver("0xC1", "settext");
        d.Select(0);
        d.InlineTemps.IsChecked = false;
        Dispatcher.UIThread.RunJobs();
        Assert.Equal("SetText(T)", d.Selected?.Text);
        d.InlineTemps.IsChecked = true;
        Dispatcher.UIThread.RunJobs();
        Assert.Equal("SetText(GetName())", d.Selected?.Text);

        d.Click("str.Script.OpenCall");
        d.InlineTemps.IsChecked = false;
        Dispatcher.UIThread.RunJobs();
        d.Click("str.Script.Back");
        Assert.Equal("SetText(T)", d.Selected?.Text);
        d.InlineTemps.IsChecked = true;
        Dispatcher.UIThread.RunJobs();
        d.Close();
    });

    [Fact]
    public Task The_switch_keeps_the_place_of_a_listing_that_is_still_being_read() => Headless.Run(() =>
    {
        var d = new Driver("0xA");
        d.Select(1);
        d.Dump.Hold = new TaskCompletionSource();
        d.Click("str.Script.OpenCall");                 // at the event's start
        d.InlineTemps.IsChecked = false;
        Dispatcher.UIThread.RunJobs();
        d.InlineTemps.IsChecked = true;
        Dispatcher.UIThread.RunJobs();
        Assert.Null(d.Selected);
        d.Dump.Hold.SetResult();
        Dispatcher.UIThread.RunJobs();
        Assert.Equal("self.Angle = 90.0", d.Selected?.Text);
        d.Close();
    });

    /// <summary>Only the event graph takes an offset in itself: another function's first argument is its own.</summary>
    [Fact]
    public Task A_called_functions_argument_is_not_taken_for_an_offset() => Headless.Run(() =>
    {
        var d = new Driver("0xD");
        d.Select(0);
        d.Click("str.Script.OpenCall");
        Assert.Equal(3, d.Rows.Length);
        Assert.Null(d.Selected);
        d.Close();
    });

    [Fact]
    public Task A_copy_leaves_the_warning_on_screen() => Headless.Run(() =>
    {
        var d = new Driver("0xE");
        Assert.False(d.Grid.Columns[2].IsVisible);   // what an event reaches is not known here
        d.Click("str.Script.Copy");
        Assert.True(d.Says("unknown byte 0xEE at 0x0009"));
        d.Close();
    });

    [Fact]
    public Task The_Props_filter_does_not_cover_a_failed_scan_with_a_result() => Headless.Run(() =>
    {
        LiveFuncsLayout.LoadAppResources();
        var w = new FunctionPropsDialog("Open", "0xA", DispatchProxy.Create<IDumpService, Scripts>(),
                                        new ExperimentalCheckboxTests.BlankPlatform());
        w.Show();
        Dispatcher.UIThread.RunJobs();
        w.GetVisualDescendants().OfType<CheckBox>().First().IsChecked = false;
        Assert.Contains(w.GetVisualDescendants().OfType<TextBlock>(), t => t.Text == "Scan failed: pipe closed");
        w.Close();
    });

    [Fact]
    public Task A_native_function_says_that_it_has_no_script() => Headless.Run(() =>
    {
        var d = new Driver("0xC");
        Assert.Empty(d.Rows);
        Assert.True(d.Says(LiveFuncsLayout.Res("str.Script.Native")));
        Assert.False(d.Can("str.Script.Copy"));
        d.Close();
    });
}
