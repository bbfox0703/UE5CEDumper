using System.Collections.Generic;
using System.Linq;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Controls.Primitives;
using Avalonia.Controls.Templates;
using Avalonia.Interactivity;
using Avalonia.Layout;
using Avalonia.Media;
using Avalonia.Threading;
using UE5DumpUI.Core;
using UE5DumpUI.Helpers;
using UE5DumpUI.Models;

namespace UE5DumpUI.Views;

/// <summary>
/// A Blueprint function's bytecode as text, one statement a row (walk_function_script). A jump can be followed to its
/// target and a called function opened in the same window, with Back. What the rows, the filter and the status line say
/// is <see cref="FunctionScriptListing"/>'s.
///
/// The columns do not sort: the order of the statements is the order they are stored in, and a sorted listing would
/// read as another program. Code-behind, with typed template lambdas, to stay AOT-safe like the other dialogs.
/// </summary>
public sealed class FunctionScriptDialog : ManagedDialogWindow
{
    /// <summary>A place in the history: a function, and the statement that was selected there.</summary>
    private readonly record struct Place(string Name, string Address, int? At);

    private const int PageSize = 5000;
    private static readonly FontFamily Mono = new("Consolas, Courier New, monospace");

    private readonly IDumpService _dump;
    private readonly IPlatformService _platform;
    private readonly CancellationTokenSource _closed = new();
    private readonly Stack<Place> _back = new();
    private readonly KeywordSearchMemory _filterMemory;

    /// <summary>How the next dialog opens: as this one was left.</summary>
    private static bool s_inlineTemps = true;

    private readonly TextBlock _title;
    private readonly TextBlock _status;
    private readonly AutoCompleteBox _filter;
    private readonly CheckBox _inlineTemps;
    private readonly DataGrid _grid;
    private readonly DataGridColumn _eventsColumn;
    private readonly TextBox _detail;
    private readonly Button _btnBack;
    private readonly Button _btnJump;
    private readonly Button _btnOpenCall;
    private readonly Button _btnCopy;

    private Place _here;
    private string _heading = "";
    private string _statusText = "";
    private string _statusColor = "#D4D4D4";
    private List<FunctionScriptRow> _rows = new();
    private List<FunctionScriptRow> _shown = new();
    // The load whose reply may still be shown: a slower one for a function the user has left is dropped.
    private int _load;

    /// <summary>Resolve the owner window and show. No-op without an address, a platform service or a window.</summary>
    /// <param name="filter">Text to start the filter box with, e.g. the field whose uses led here.</param>
    /// <param name="owner">The dialog this one opens over; null for the main window.</param>
    public static async Task ShowForFunctionAsync(
        string funcName, string funcAddr, IDumpService dump, IPlatformService? platform,
        string filter = "", Window? owner = null)
    {
        if (string.IsNullOrEmpty(funcAddr) || funcAddr == "0x0" || platform == null) return;
        owner ??= (Application.Current?.ApplicationLifetime as
            Avalonia.Controls.ApplicationLifetimes.IClassicDesktopStyleApplicationLifetime)?.MainWindow;
        if (owner == null) return;
        await new FunctionScriptDialog(funcName, funcAddr, dump, platform, filter).ShowDialog(owner);
    }

    public FunctionScriptDialog(
        string funcName, string funcAddr, IDumpService dump, IPlatformService platform, string filter = "")
    {
        _dump = dump;
        _platform = platform;
        _here = new Place(funcName ?? "", funcAddr ?? "", null);

        Width = 1040;
        MinWidth = 640;
        Height = 640;
        MinHeight = 360;
        WindowStartupLocation = WindowStartupLocation.CenterOwner;
        CanResize = true;
        Background = Brush("#1E1E1E");

        var root = new DockPanel { Margin = new Thickness(12) };

        var top = new Grid
        {
            ColumnDefinitions = new ColumnDefinitions("Auto,8,*,8,Auto,8,300"),
            Margin = new Thickness(0, 0, 0, 8),
        };
        _btnBack = MakeButton("str.Script.Back", "str.Tip.Script.Back", (_, _) => GoBack());
        _title = new TextBlock
        {
            Foreground = Brush("#DCDCAA"), FontSize = 12,
            VerticalAlignment = VerticalAlignment.Center, TextTrimming = TextTrimming.CharacterEllipsis,
        };
        _filter = new AutoCompleteBox
        {
            PlaceholderText = Res.Get("str.Script.FilterHint"), FilterMode = AutoCompleteFilterMode.Contains,
            Text = filter, Padding = new Thickness(4, 2), VerticalAlignment = VerticalAlignment.Center,
        };
        ToolTip.SetTip(_filter, Res.Get("str.Tip.Script.Filter"));
        _filterMemory = new KeywordSearchMemory(() => (_filter.Text, _shown.Count > 0));
        _filter.ItemsSource = _filterMemory.History;
        _filter.TextChanged += (_, _) =>
        {
            ShowRows(Selected);
            _filterMemory.Schedule(_filter.Text);
        };
        _inlineTemps = new CheckBox
        {
            Content = Res.Get("str.Script.InlineTemps"), IsChecked = s_inlineTemps, Foreground = Brush("#D4D4D4"),
            FontSize = 12, VerticalAlignment = VerticalAlignment.Center,
        };
        ToolTip.SetTip(_inlineTemps, Res.Get("str.Tip.Script.InlineTemps"));
        _inlineTemps.IsCheckedChanged += async (_, _) =>
        {
            s_inlineTemps = _inlineTemps.IsChecked == true;
            // With nothing selected, a listing that is still being read, or failed, keeps the place it was to show.
            _here = _here with { At = Selected?.Statement ?? _here.At };
            await LoadAsync();
        };
        Grid.SetColumn(_title, 2);
        Grid.SetColumn(_inlineTemps, 4);
        Grid.SetColumn(_filter, 6);
        top.Children.AddRange(new Control[] { _btnBack, _title, _inlineTemps, _filter });
        DockPanel.SetDock(top, Dock.Top);
        root.Children.Add(top);

        _status = new TextBlock { FontSize = 11, Margin = new Thickness(0, 0, 0, 6), TextWrapping = TextWrapping.Wrap };
        DockPanel.SetDock(_status, Dock.Top);
        root.Children.Add(_status);

        var buttons = new WrapPanel { HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 8, 0, 0) };
        _btnJump = MakeButton("str.Script.Jump", "str.Tip.Script.Jump", (_, _) => Jump());
        _btnOpenCall = MakeButton("str.Script.OpenCall", "str.Tip.Script.OpenCall", (_, _) => OpenCall());
        _btnCopy = MakeButton("str.Script.Copy", "str.Tip.Script.Copy", OnCopyClicked);
        var close = new Button { Content = Res.Get("str.Script.Close"), Padding = new Thickness(14, 6) };
        close.Click += (_, _) => Close();
        foreach (var b in new[] { _btnJump, _btnOpenCall, _btnCopy })
        {
            b.Margin = new Thickness(0, 0, 8, 0);
            buttons.Children.Add(b);
        }
        buttons.Children.Add(close);
        DockPanel.SetDock(buttons, Dock.Bottom);
        root.Children.Add(buttons);

        // The selected statement in full: a statement with a long argument list does not fit a row.
        _detail = new TextBox
        {
            IsReadOnly = true, TextWrapping = TextWrapping.Wrap, FontFamily = Mono, FontSize = 12,
            MinHeight = 48, MaxHeight = 130, Margin = new Thickness(0, 8, 0, 0),
        };
        DockPanel.SetDock(_detail, Dock.Bottom);
        root.Children.Add(_detail);

        _grid = new DataGrid
        {
            AutoGenerateColumns = false, IsReadOnly = true, CanUserResizeColumns = true,
            CanUserReorderColumns = false, CanUserSortColumns = false,
            GridLinesVisibility = DataGridGridLinesVisibility.None,
            HeadersVisibility = DataGridHeadersVisibility.Column,
            SelectionMode = DataGridSelectionMode.Single, FontSize = 12,
        };
        _grid.Columns.Add(Column("str.Script.ColAt", new DataGridLength(84), r => r.AtText, _ => "#808080"));
        _grid.Columns.Add(Column("str.Script.ColText", new DataGridLength(1, DataGridLengthUnitType.Star),
            r => r.Text, r => r.IsLabel ? "#DCDCAA" : r.Target != null ? "#C586C0" : "#D4D4D4"));
        _eventsColumn = Column("str.Script.ColEvents", new DataGridLength(200), r => r.IsLabel ? "" : r.Events, _ => "#4EC9B0");
        _grid.Columns.Add(_eventsColumn);
        _grid.SelectionChanged += (_, _) => SyncSelection();
        _grid.OnRowDoubleTapped(() => { if (Selected?.Target != null) Jump(); else OpenCall(); });
        root.Children.Add(_grid);

        Content = root;
        SyncSelection();
        Opened += async (_, _) => await LoadAsync();
        Closed += (_, _) =>
        {
            _closed.Cancel();
            _filterMemory.Dispose();
        };
    }

    private static SolidColorBrush Brush(string color) => new(Color.Parse(color));

    private static Button MakeButton(string key, string tipKey, EventHandler<RoutedEventArgs> click)
    {
        var button = new Button { Content = Res.Get(key), Padding = new Thickness(12, 6) };
        ToolTip.SetTip(button, Res.Get(tipKey));
        ToolTip.SetShowOnDisabled(button, true);
        button.Click += click;
        return button;
    }

    private static DataGridTemplateColumn Column(
        string headerKey, DataGridLength width, Func<FunctionScriptRow, string> text, Func<FunctionScriptRow, string> color)
        => new()
        {
            Header = Res.Get(headerKey),
            Width = width,
            CellTemplate = new FuncDataTemplate<FunctionScriptRow>((r, _) => new TextBlock
            {
                Text = r == null ? "" : text(r),
                Foreground = Brush(r == null ? "#D4D4D4" : color(r)),
                FontFamily = Mono,
                TextTrimming = TextTrimming.CharacterEllipsis,
                VerticalAlignment = VerticalAlignment.Center,
                Margin = new Thickness(4, 1),
            }, supportsRecycling: false),
        };

    private FunctionScriptRow? Selected => _grid.SelectedItem as FunctionScriptRow;

    private async Task LoadAsync()
    {
        int load = ++_load;
        var place = _here;
        _rows = new List<FunctionScriptRow>();
        _shown = _rows;
        _grid.ItemsSource = null;
        _eventsColumn.IsVisible = false;
        _heading = $"{place.Name}  @ {place.Address}";
        _title.Text = _heading;
        Title = Res.Format("str.Script.Title", place.Name);
        Say(Res.Get("str.Script.Loading"), "#808080");
        SyncSelection();
        try
        {
            var script = await ReadAllAsync(place.Address, _inlineTemps.IsChecked == true, _closed.Token);
            if (load != _load) return;
            if (script.FuncName.Length > 0)
            {
                _heading = $"{script.OwnerClass}.{script.FuncName}  @ {place.Address}";
                _title.Text = _heading;
            }
            _rows = FunctionScriptListing.Rows(script);
            _eventsColumn.IsVisible = script.Complete && script.Entries.Count > 0;
            (_statusText, bool warning) = FunctionScriptListing.Status(script);
            _statusColor = warning ? "#E0A050" : script.Method == "bytecode" ? "#4EC9B0" : "#D4D4D4";
            Say(_statusText, _statusColor);
            ShowRows(place.At is { } at ? FunctionScriptListing.RowAt(_rows, at, script.Inlined > 0) : null);
        }
        catch (OperationCanceledException) when (_closed.IsCancellationRequested) { /* the dialog is gone */ }
        catch (Exception ex)
        {
            if (load != _load) return;
            Say(Res.Format("str.Script.Failed", ex.Message), "#F44747");
        }
    }

    /// <summary>Every page of the listing as one result. The statements of a large event graph do not come in one
    /// reply.</summary>
    private async Task<FunctionScriptResult> ReadAllAsync(string address, bool inlineTemps, CancellationToken ct)
    {
        var script = await _dump.WalkFunctionScriptAsync(address, 0, PageSize, inlineTemps, ct);
        for (var page = script; page.Truncated && page.Lines.Count > 0;)
        {
            page = await _dump.WalkFunctionScriptAsync(address, script.Lines.Count, PageSize, inlineTemps, ct);
            script.Lines.AddRange(page.Lines);
        }
        return script;
    }

    private void Say(string text, string color)
    {
        _status.Text = text;
        _status.Foreground = Brush(color);
    }

    private void ShowRows(FunctionScriptRow? select)
    {
        _shown = FunctionScriptListing.Filter(_rows, _filter.Text);
        _grid.ItemsSource = _shown;
        if (select != null && _shown.Contains(select))
        {
            _grid.SelectedItem = select;
            // Once the grid has laid the new rows out: until then it has nothing to scroll, and ignores it.
            Dispatcher.UIThread.Post(() =>
            {
                if (ReferenceEquals(Selected, select)) _grid.ScrollIntoView(select, null);
            }, DispatcherPriority.Background);
        }
        SyncSelection();
    }

    private void SyncSelection()
    {
        var row = Selected;
        _detail.Text = row?.Text ?? "";
        _btnBack.IsEnabled = _back.Count > 0;
        _btnJump.IsEnabled = row?.Target != null;
        _btnOpenCall.IsEnabled = row?.OpenableCalls.Any() == true;
        _btnCopy.IsEnabled = _shown.Count > 0;
    }

    /// <summary>Select the statement at an offset. A filter that hides it is cleared: the jump was asked for.</summary>
    private void GoTo(int at)
    {
        if (FunctionScriptListing.RowAt(_rows, at) is not { } row) return;
        if (!_shown.Contains(row))
        {
            _filterMemory.Flush();
            _filter.Text = "";
        }
        ShowRows(row);
    }

    private void Jump()
    {
        if (Selected?.Target is { } target) GoTo(target);
    }

    private void OpenCall()
    {
        var calls = Selected?.OpenableCalls.ToList();
        if (calls == null || calls.Count == 0) return;
        if (calls.Count == 1)
        {
            Open(calls[0]);
            return;
        }
        var menu = new MenuFlyout();
        foreach (var call in calls)
        {
            // A TextBlock, not the name itself: in a menu item's text an underscore marks an access key and is not shown.
            var item = new MenuItem { Header = new TextBlock { Text = call.Name } };
            item.Click += (_, _) => Open(call);
            menu.Items.Add(item);
        }
        menu.ShowAt(_btnOpenCall);
    }

    private async void Open(FunctionScriptCall call)
    {
        _back.Push(_here with { At = Selected?.Statement });
        // Only the event graph's first argument is an offset in it. Another function's is a value of its own.
        bool isEventGraph = call.Name.StartsWith("ExecuteUbergraph", StringComparison.Ordinal);
        _here = new Place(call.Name, call.FuncAddress, isEventGraph ? call.Entry : null);
        ClearFilter();
        await LoadAsync();
    }

    private async void GoBack()
    {
        if (!_back.TryPop(out var place)) return;
        _here = place;
        ClearFilter();
        await LoadAsync();
    }

    private void ClearFilter()
    {
        _filterMemory.Flush();
        _filter.Text = "";
    }

    private async void OnCopyClicked(object? sender, RoutedEventArgs e)
    {
        int load = _load, rows = _shown.Count;
        bool copied = await _platform.CopyToClipboardAsync(FunctionScriptListing.ToText(_heading, _statusText, _shown));
        if (load != _load) return;
        // Next to the status, not in its place: that line may say how far the listing can be trusted.
        Say(_statusText + " " + (copied ? Res.Format("str.Script.Copied", rows) : ClipboardConvenience.NotCopiedText(_heading)),
            copied ? _statusColor : "#F44747");
    }
}
