using System.Reflection;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Controls.Primitives;
using Avalonia.Headless;
using Avalonia.Input;
using Avalonia.Threading;
using Avalonia.VisualTree;
using UE5DumpUI.Core;
using UE5DumpUI.Models;
using UE5DumpUI.Views;
using Xunit;
using static UE5DumpUI.HeadlessTests.LiveFuncsLayout;

namespace UE5DumpUI.HeadlessTests;

/// <summary>[PICKER-DOUBLECLICK-OFF-ROW] A double-click takes the row under the pointer. On a header, a scroll bar or the
/// space below the rows there is none, and the row selected earlier is not what was clicked: one of these lists injects
/// into the process it accepts. [INVOKE-PICKER-DERIVED] is the instance picker's search.</summary>
public class RowDoubleTapTests
{
    private static void DoubleClick(Window w, Point p)
    {
        for (int i = 0; i < 2; i++)
        {
            w.MouseDown(p, MouseButton.Left);
            if (w.IsVisible) w.MouseUp(p, MouseButton.Left);   // the second press may have closed it
        }
        Dispatcher.UIThread.RunJobs();
    }

    private static Point Centre(Visual v, Window w) =>
        v.TranslatePoint(new Point(v.Bounds.Width / 2, v.Bounds.Height / 2), w)!.Value;

    private static Point NearBottom(Visual v, Window w) =>
        v.TranslatePoint(new Point(v.Bounds.Width / 2, v.Bounds.Height - 30), w)!.Value;

    private static T Make<T>(params object[] args) => (T)Activator.CreateInstance(
        typeof(T), BindingFlags.Instance | BindingFlags.NonPublic | BindingFlags.Public, null, args, null)!;

    [Fact]
    public Task A_process_is_taken_by_a_double_click_on_its_row_only() => Headless.Run(() =>
    {
        IReadOnlyList<GameProcessInfo> games = [new GameProcessInfo(7, "Game.exe", "", true)];
        foreach (bool onRow in new[] { false, true })
        {
            var w = Make<ProcessPickerWindow>((Func<bool, Task<IReadOnlyList<GameProcessInfo>>>)(_ => Task.FromResult(games)));
            bool closed = false;
            w.Closed += (_, _) => closed = true;
            w.Show();
            Dispatcher.UIThread.RunJobs();
            var list = w.GetVisualDescendants().OfType<ListBox>().Single();
            list.SelectedIndex = 0;
            Dispatcher.UIThread.RunJobs();
            DoubleClick(w, onRow ? Centre(list.GetVisualDescendants().OfType<ListBoxItem>().Single(), w) : NearBottom(list, w));
            Assert.Equal(onRow, closed);
            if (!closed) w.Close();
        }
    });

    [Fact]
    public Task A_pipe_is_taken_by_a_double_click_on_its_row_only() => Headless.Run(() =>
    {
        LoadAppResources();
        foreach (bool onRow in new[] { false, true })
        {
            var w = Make<PipeTargetPickerWindow>((IReadOnlyList<PipeTarget>)[new PipeTarget(7, "Game.exe", null)]);
            bool closed = false;
            w.Closed += (_, _) => closed = true;
            w.Show();
            Dispatcher.UIThread.RunJobs();
            var list = w.GetVisualDescendants().OfType<ListBox>().Single();
            DoubleClick(w, onRow ? Centre(list.GetVisualDescendants().OfType<ListBoxItem>().Single(), w) : NearBottom(list, w));
            Assert.Equal(onRow, closed);
            if (!closed) w.Close();
        }
    });

    /// <summary>The dump service behind the instance picker: what each search answers, and which were asked.</summary>
    public class Finder : DispatchProxy
    {
        public static readonly List<string> Asked = new();
        public static FindInstancesResult Derived = new(), ByName = new();
        protected override object? Invoke(MethodInfo? method, object?[]? args)
        {
            Asked.Add($"{method!.Name}({args![0]})");
            return Task.FromResult(method.Name == "FindInstancesAsync" ? ByName : Derived);
        }
    }

    private static InstanceResult Row(string name) => new() { Address = "0x10", Index = 1, Name = name, ClassName = "BP_Hero_C" };

    private static (ObjectInstancePickerDialog w, DataGrid grid, Func<string> status) Picker(string expected)
    {
        LoadAppResources();
        Finder.Asked.Clear();
        var w = new ObjectInstancePickerDialog(expected, DispatchProxy.Create<IDumpService, Finder>());
        w.Show();
        Dispatcher.UIThread.RunJobs();
        return (w, w.GetVisualDescendants().OfType<DataGrid>().Single(),
                () => string.Join("|", w.GetVisualDescendants().OfType<TextBlock>().Select(t => t.Text)));
    }

    [Fact]
    public Task An_instance_is_taken_by_a_double_click_on_its_row_only() => Headless.Run(() =>
    {
        foreach (var where in new[] { "header", "below", "scroll bar", "row" })
        {
            Finder.Derived = Finder.ByName = new FindInstancesResult
            {
                Instances = Enumerable.Range(0, where == "scroll bar" ? 300 : 1).Select(i => Row($"Hero_{i}")).ToList(),
            };
            var (w, grid, _) = Picker("Character");
            bool closed = false;
            w.Closed += (_, _) => closed = true;
            grid.SelectedIndex = 0;
            Dispatcher.UIThread.RunJobs();
            DoubleClick(w, where switch
            {
                "header" => Centre(grid.GetVisualDescendants().OfType<DataGridColumnHeader>().First(h => h.Content is "Class"), w),
                "below" => NearBottom(grid, w),
                "scroll bar" => NearBottom(grid.GetVisualDescendants().OfType<ScrollBar>()
                                               .Single(b => b.Orientation == Avalonia.Layout.Orientation.Vertical), w),
                _ => Centre(grid.GetVisualDescendants().OfType<DataGridRow>().Single(), w),
            });
            Assert.True(closed == (where == "row"), $"{where}: closed={closed}");
            if (!closed) w.Close();
        }
    });

    [Fact]
    public Task The_instance_picker_searches_by_derivation() => Headless.Run(() =>
    {
        Finder.Derived = new FindInstancesResult { Instances = { Row("Hero_1") }, Scanned = 9, Derived = true };
        Finder.ByName = new FindInstancesResult();
        var (w, grid, status) = Picker("Character");
        Assert.Equal(new[] { "FindInstancesDerivedFromAsync(Character)" }, Finder.Asked);
        Assert.Single(grid.ItemsSource!.Cast<object>());
        Assert.Contains("1 live object(s) of Character or of a class derived from it", status());
        w.Close();

        Finder.Derived = new FindInstancesResult { Instances = { Row("Hero_1") }, Derived = true, Truncated = true };
        (w, _, status) = Picker("Character");
        Assert.Contains("STOPPED at the 1-row cap", status());
        w.Close();
        Finder.Derived = new FindInstancesResult { Derived = true, Aborted = true };
        (w, _, status) = Picker("Character");
        Assert.Contains("SCAN CANCELLED", status());
        Assert.DoesNotContain("No live object", status());
        w.Close();

        // Nothing alive: for the parameter's own class that is the answer; what the user typed is part of a name.
        Finder.Derived = new FindInstancesResult { Derived = true };
        Finder.ByName = new FindInstancesResult { Instances = { Row("Hero_1") } };
        (w, grid, status) = Picker("Character");
        Assert.Single(Finder.Asked);
        Assert.Contains("No live object is of Character", status());
        w.GetVisualDescendants().OfType<TextBox>().First().Text = "Hero";
        w.GetVisualDescendants().OfType<Button>().Single(b => b.Content is "Refresh").RaiseEvent(new(Button.ClickEvent));
        Dispatcher.UIThread.RunJobs();
        Assert.Equal(new[] { "FindInstancesDerivedFromAsync(Hero)", "FindInstancesAsync(Hero)" }, Finder.Asked.Skip(1));
        Assert.Contains("whose class name contains Hero", status());
        Assert.Single(grid.ItemsSource!.Cast<object>());
        w.Close();

        // A DLL older than the option answered the name test.
        Finder.Derived = new FindInstancesResult { Instances = { Row("Hero_1") } };
        (w, _, status) = Picker("Character");
        Assert.Contains("whose class name contains Character", status());
        w.Close();
    });
}
