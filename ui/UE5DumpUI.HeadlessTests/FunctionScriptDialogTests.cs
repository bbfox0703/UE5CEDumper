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

        protected override object? Invoke(MethodInfo? method, object?[]? args)
        {
            if (method!.Name != nameof(IDumpService.WalkFunctionScriptAsync)) throw new NotSupportedException(method.Name);
            var (addr, first) = ((string)args![0]!, (int)args[1]!);
            Asked.Add((addr, first));
            return Task.FromResult(addr switch
            {
                "0xA" => Script("Open", first, 100, [],
                    new() { At = 0, Text = "if not (self.Locked) goto 0009", Target = 9 },
                    new() { At = 5, Text = "ExecuteUbergraph_Door(40)",
                            Calls = [new() { Name = "ExecuteUbergraph_Door", FuncAddress = "0xB", Entry = 40 }] },
                    new() { At = 9, Text = "self.Knock()", Calls = [new() { Name = "Knock" }] }),
                "0xB" => Script("ExecuteUbergraph_Door", first, 2, [new() { At = 40, Name = "Open" }],
                    new() { At = 0, Text = "goto [EntryPoint]" }, new() { At = 20, Text = "return" },
                    new() { At = 40, Text = "self.Angle = 90.0", Events = [0] }),
                _ => new FunctionScriptResult { Method = "native" },
            });
        }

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
    public Task A_native_function_says_that_it_has_no_script() => Headless.Run(() =>
    {
        var d = new Driver("0xC");
        Assert.Empty(d.Rows);
        Assert.True(d.Says(LiveFuncsLayout.Res("str.Script.Native")));
        Assert.False(d.Can("str.Script.Copy"));
        d.Close();
    });
}
