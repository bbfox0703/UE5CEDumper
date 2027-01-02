using System.Collections;
using System.Collections.Generic;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Controls.Templates;
using Avalonia.Input;
using Avalonia.Interactivity;
using Avalonia.Layout;
using Avalonia.Media;
using Avalonia.Threading;
using UE5DumpUI.Core;
using UE5DumpUI.Helpers;
using UE5DumpUI.Models;

namespace UE5DumpUI.Views;

/// <summary>
/// Invoke param picker: modal dialog that lists live UObject
/// instances matching an expected UClass, returns the chosen instance's
/// address back to the caller. Opens from <see cref="InvokeParamDialog"/>
/// when the user clicks "Pick..." next to a pointer-flavoured parameter.
///
/// Mechanics:
/// <list type="bullet">
/// <item>Searches on open for the live objects of the expected class or of one derived from
///     it, which is what an object parameter accepts. [INVOKE-PICKER-DERIVED]</item>
/// <item>User can edit the class filter + toggle exact-match + refresh. A filter that is no
///     class with a live object is searched for in the class names, and the status says so.</item>
/// <item>Double-click a row OR click "Use selected" → <c>Close(addressHex)</c>.</item>
/// <item>Cancel → <c>Close(null)</c>.</item>
/// </list>
///
/// Code-behind only (no XAML / CompiledBinding) to stay AOT-safe like the
/// rest of the project. Visuals mirror InvokeParamDialog's palette.
/// </summary>
public sealed class ObjectInstancePickerDialog : ManagedDialogWindow
{
    /// <summary>
    /// AOT-safe column sort comparers, keyed by SortMemberPath.
    /// <para><b>Not a nice-to-have</b>: sortable headers without them still work in the
    /// non-AOT default build, but the build we SHIP is the trimmed one, where they would be
    /// dead for every user.</para>
    /// </summary>
    private static readonly IReadOnlyDictionary<string, IComparer> PickerSortComparers =
        new Dictionary<string, IComparer>
        {
            ["Index"]     = DataGridSortComparers.Number<InstanceResult>(r => r.Index),
            // Hex, not Ordinal: the cell shows "0x…" and the sort must be numeric.
            ["Address"]   = DataGridSortComparers.Hex<InstanceResult>(r => r.AddressValue),
            ["ClassName"] = DataGridSortComparers.Ordinal<InstanceResult>(r => r.ClassName),
            ["Name"]      = DataGridSortComparers.Ordinal<InstanceResult>(r => r.Name),
        };

    private readonly IDumpService _dump;
    private readonly string _expectedClassName;
    private TextBox _classBox = null!;
    private CheckBox _exactBox = null!;
    private TextBlock _statusLabel = null!;
    private DataGrid _grid = null!;
    private Button _btnUse = null!;
    private Button _btnRefresh = null!;
    private Button _btnCancel = null!;

    public ObjectInstancePickerDialog(string expectedClassName, IDumpService dump)
    {
        _expectedClassName = expectedClassName ?? "";
        _dump = dump;

        Title = string.IsNullOrEmpty(_expectedClassName)
            ? "Pick UObject instance"
            : $"Pick UObject instance — expected: {_expectedClassName}";
        Width = 720;
        MinWidth = 480;
        Height = 520;
        MinHeight = 320;
        WindowStartupLocation = WindowStartupLocation.CenterOwner;
        CanResize = true;
        Background = new SolidColorBrush(Color.Parse("#1E1E1E"));

        var root = new DockPanel { Margin = new Thickness(12) };

        // === Top: search row ===
        var topRow = new Grid
        {
            ColumnDefinitions = new ColumnDefinitions("Auto,8,*,8,Auto,8,Auto"),
            Margin = new Thickness(0, 0, 0, 8),
        };

        var classLbl = new TextBlock
        {
            Text = "Class filter:",
            Foreground = new SolidColorBrush(Color.Parse("#DCDCAA")),
            FontSize = 12,
            VerticalAlignment = VerticalAlignment.Center,
        };
        Grid.SetColumn(classLbl, 0);
        topRow.Children.Add(classLbl);

        _classBox = new TextBox
        {
            Text = _expectedClassName,
            FontSize = 12,
            Padding = new Thickness(4, 2),
        };
        Grid.SetColumn(_classBox, 2);
        topRow.Children.Add(_classBox);

        _exactBox = new CheckBox
        {
            Content = "Exact",
            IsChecked = false,
            Foreground = new SolidColorBrush(Color.Parse("#D4D4D4")),
            FontSize = 12,
            VerticalAlignment = VerticalAlignment.Center,
        };
        Grid.SetColumn(_exactBox, 4);
        topRow.Children.Add(_exactBox);

        _btnRefresh = new Button
        {
            Content = "Refresh",
            Padding = new Thickness(10, 4),
        };
        _btnRefresh.Click += OnRefreshClicked;
        Grid.SetColumn(_btnRefresh, 6);
        topRow.Children.Add(_btnRefresh);

        DockPanel.SetDock(topRow, Dock.Top);
        root.Children.Add(topRow);

        // === Status label (under search row) ===
        _statusLabel = new TextBlock
        {
            Text = "Searching...",
            Foreground = new SolidColorBrush(Color.Parse("#808080")),
            FontSize = 11,
            Margin = new Thickness(0, 0, 0, 6),
        };
        DockPanel.SetDock(_statusLabel, Dock.Top);
        root.Children.Add(_statusLabel);

        // === Bottom: action buttons ===
        var btnRow = new StackPanel
        {
            Orientation = Avalonia.Layout.Orientation.Horizontal,
            HorizontalAlignment = HorizontalAlignment.Right,
            Margin = new Thickness(0, 8, 0, 0),
        };

        _btnUse = new Button
        {
            Content = "Use selected",
            Padding = new Thickness(14, 6),
            Margin = new Thickness(0, 0, 8, 0),
            IsEnabled = false,
        };
        _btnUse.Click += OnUseClicked;
        btnRow.Children.Add(_btnUse);

        _btnCancel = new Button
        {
            Content = "Cancel",
            Padding = new Thickness(14, 6),
        };
        _btnCancel.Click += (_, _) => Close(null);
        btnRow.Children.Add(_btnCancel);

        DockPanel.SetDock(btnRow, Dock.Bottom);
        root.Children.Add(btnRow);

        // === Center: instance grid ===
        _grid = new DataGrid
        {
            AutoGenerateColumns = false,
            IsReadOnly = true,
            CanUserResizeColumns = true,
            CanUserReorderColumns = false,
            CanUserSortColumns = true,
            GridLinesVisibility = DataGridGridLinesVisibility.Horizontal,
            HeadersVisibility = DataGridHeadersVisibility.Column,
            SelectionMode = DataGridSelectionMode.Single,
            FontSize = 12,
        };
        // AOT-safe columns: typed lambda templates instead of
        // `new Binding(propertyName)` -- the string-based Binding ctor is
        // ReflectionBinding (IL2026 / IL3050) and would silently render
        // blank cells under PublishAot=true. FuncDataTemplate<T> resolves
        // each cell value via direct property access, no reflection.
        // SortMemberPath + an explicit CustomSortComparer (wired below): the path
        // alone is not enough, because the reflection sort behind it is trimmed in
        // the build we actually ship. See PickerSortComparers.
        _grid.Columns.Add(new DataGridTemplateColumn
        {
            Header = "Index",
            Width = new DataGridLength(70),
            SortMemberPath = nameof(InstanceResult.Index),
            CellTemplate = new FuncDataTemplate<InstanceResult>(
                (ir, _) => new TextBlock
                {
                    Text = ir?.Index.ToString() ?? "",
                    VerticalAlignment = VerticalAlignment.Center,
                    Margin = new Thickness(4, 0),
                }, supportsRecycling: false),
        });
        _grid.Columns.Add(new DataGridTemplateColumn
        {
            Header = "Address",
            Width = new DataGridLength(180),
            SortMemberPath = nameof(InstanceResult.Address),
            CellTemplate = new FuncDataTemplate<InstanceResult>(
                (ir, _) => new TextBlock
                {
                    Text = ir?.Address ?? "",
                    VerticalAlignment = VerticalAlignment.Center,
                    Margin = new Thickness(4, 0),
                }, supportsRecycling: false),
        });
        _grid.Columns.Add(new DataGridTemplateColumn
        {
            Header = "Class",
            Width = new DataGridLength(200),
            SortMemberPath = nameof(InstanceResult.ClassName),
            CellTemplate = new FuncDataTemplate<InstanceResult>(
                (ir, _) => new TextBlock
                {
                    Text = ir?.ClassName ?? "",
                    VerticalAlignment = VerticalAlignment.Center,
                    Margin = new Thickness(4, 0),
                }, supportsRecycling: false),
        });
        _grid.Columns.Add(new DataGridTemplateColumn
        {
            Header = "Name",
            Width = new DataGridLength(1, DataGridLengthUnitType.Star),
            SortMemberPath = nameof(InstanceResult.Name),
            CellTemplate = new FuncDataTemplate<InstanceResult>(
                (ir, _) => new TextBlock
                {
                    Text = ir?.Name ?? "",
                    VerticalAlignment = VerticalAlignment.Center,
                    Margin = new Thickness(4, 0),
                }, supportsRecycling: false),
        });
        _grid.WireSortComparers(PickerSortComparers);
        _grid.SelectionChanged += (_, _) => _btnUse.IsEnabled = _grid.SelectedItem is InstanceResult;
        _grid.OnRowDoubleTapped(UseSelected);   // the primary "this one" gesture, as in the panels

        root.Children.Add(_grid);

        Content = root;

        Opened += async (_, _) => await RunSearchAsync();
    }

    private async void OnRefreshClicked(object? sender, RoutedEventArgs e)
        => await RunSearchAsync();

    private async Task RunSearchAsync()
    {
        var cls = _classBox.Text?.Trim() ?? "";
        if (string.IsNullOrEmpty(cls))
        {
            _statusLabel.Text = "Enter a class name to search.";
            _statusLabel.Foreground = new SolidColorBrush(Color.Parse("#F44747"));
            _grid.ItemsSource = null;
            return;
        }

        _btnRefresh.IsEnabled = false;
        _statusLabel.Text = "Searching...";
        _statusLabel.Foreground = new SolidColorBrush(Color.Parse("#808080"));

        try
        {
            var exact = _exactBox.IsChecked == true;
            FindInstancesResult res;
            if (exact)
                res = await _dump.FindInstancesAsync(cls, exactMatch: true, limit: Constants.InstancePickerRows);
            else
            {
                res = await _dump.FindInstancesDerivedFromAsync(cls);
                // Part of a name typed by the user. Never for the parameter's own class: what merely has its name inside
                // another one is of another type, and the answer there is that nothing of it is alive.
                if (res.Derived && res.Instances.Count == 0 && !res.Aborted
                    && !string.Equals(cls, _expectedClassName, StringComparison.OrdinalIgnoreCase))
                    res = await _dump.FindInstancesAsync(cls, limit: Constants.InstancePickerRows);
            }
            _grid.ItemsSource = res.Instances;

            int n = res.Instances.Count;
            bool byName = !exact && !res.Derived;
            _statusLabel.Text =
                (exact ? Res.Format("str.InstancePicker.Exact", n, cls, res.Scanned)
                 : byName ? Res.Format("str.InstancePicker.ByName", n, cls)
                 : n == 0 && !res.Aborted ? Res.Format("str.InstancePicker.NoneAlive", cls)
                 : Res.Format("str.InstancePicker.Derived", n, cls, res.Scanned))
                + (res.Aborted ? PartialResultNotice.Cancelled()
                   : res.Truncated ? PartialResultNotice.RowCap(n, "objects", "narrow the class filter") : "");
            // Green says "every object that fits": not part of them, and not objects that may be of another type.
            _statusLabel.Foreground = new SolidColorBrush(Color.Parse(
                res.Aborted || res.Truncated || (byName && n > 0) ? "#CCA700" : n > 0 ? "#4EC9B0" : "#D4D4D4"));
        }
        catch (Exception ex)
        {
            _statusLabel.Text = $"Search failed: {ex.Message}";
            _statusLabel.Foreground = new SolidColorBrush(Color.Parse("#F44747"));
            _grid.ItemsSource = null;
        }
        finally
        {
            _btnRefresh.IsEnabled = true;
            _btnUse.IsEnabled = _grid.SelectedItem is InstanceResult;
        }
    }

    private void OnUseClicked(object? sender, RoutedEventArgs e) => UseSelected();

    private void UseSelected()
    {
        if (_grid.SelectedItem is InstanceResult ir && !string.IsNullOrEmpty(ir.Address))
            Close(ir.Address);
    }
}
