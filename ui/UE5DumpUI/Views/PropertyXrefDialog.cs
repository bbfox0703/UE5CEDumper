using System.Collections;
using System.Collections.Generic;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Controls.Templates;
using Avalonia.Input;
using Avalonia.Interactivity;
using Avalonia.Layout;
using Avalonia.Media;
using UE5DumpUI.Core;
using UE5DumpUI.Helpers;
using UE5DumpUI.Models;

namespace UE5DumpUI.Views;

/// <summary>
/// Shows which UFunctions reference a given FProperty (find_property_xrefs):
/// answers "which methods use this field?". Opened from the Class Struct panel
/// field grid context menu.
///
/// Static Kismet-bytecode scan — Blueprint/script functions only. Native
/// (C++) functions have empty bytecode and are invisible; this is surfaced in
/// the footer so an empty result on an engine field doesn't read as a failure.
///
/// Code-behind only (no XAML / CompiledBinding) to stay AOT-safe like
/// ObjectInstancePickerDialog. Columns use FuncDataTemplate&lt;T&gt; (typed
/// lambdas) rather than the reflection-based <c>new Binding(string)</c> ctor.
/// </summary>
public sealed class PropertyXrefDialog : ManagedDialogWindow
{
    /// <summary>
    /// AOT-safe column sort comparers, keyed by SortMemberPath.
    /// Occurrences / WriteCount sort on the NUMERIC property even though the cells
    /// render "3W / 4R" — a string sort of AccessSummary would be meaningless.
    /// </summary>
    private static readonly IReadOnlyDictionary<string, IComparer> XrefSortComparers =
        new Dictionary<string, IComparer>
        {
            ["Kind"]             = DataGridSortComparers.Ordinal<PropertyXrefMatch>(r => r.Kind),
            ["Occurrences"]      = DataGridSortComparers.Number<PropertyXrefMatch>(r => r.Occurrences),
            ["WriteCount"]       = DataGridSortComparers.Number<PropertyXrefMatch>(r => r.WriteCount),
            ["OwnerClassName"]   = DataGridSortComparers.Ordinal<PropertyXrefMatch>(r => r.OwnerClassName),
            ["EventName"]        = DataGridSortComparers.Ordinal<PropertyXrefMatch>(r => r.EventName),
            ["FunctionFullName"] = DataGridSortComparers.Ordinal<PropertyXrefMatch>(r => r.FunctionFullName),
        };

    private readonly IDumpService _dump;
    private readonly IPlatformService _platform;
    private readonly string _fieldName;
    private readonly string _propAddr;
    private readonly string _classAddr;
    // Class mode: scan find_functions_by_class (which UFunctions take this class
    // as a param) instead of find_property_xrefs. Reuses the same grid/columns.
    private readonly bool _classMode;
    private CheckBox _gameOnlyBox = null!;
    private TextBlock _statusLabel = null!;
    private DataGrid _grid = null!;
    private Button _btnRefresh = null!;
    private Button _btnCopy = null!;
    private Button _btnDisasm = null!;
    private Button _btnScript = null!;
    private Button _btnLocate = null!;
    private Button _btnClose = null!;
    // Set while the Disassemble button's own push runs. SyncDisasmButton can run during that push, and it keeps
    // the button off while the flag is set: a second click mid-push would push again, adding a second record to
    // CE's table.
    private bool _disasmPushing;

    /// <summary>App-global AOBMaker bridge for the "Disassemble in CE" push. A
    /// code-behind dialog can't take per-instance DI, so MainWindowViewModel sets this;
    /// null/unavailable leaves the button shown but disabled, its tooltip saying why.</summary>
    public static IAobMakerBridge? SharedAobMaker;

    internal const string KeyDisasmOffTip = "str.Tip.Xref.DisasmOff";

    /// <summary>Raised when the user clicks "Locate class" on a row — MainWindow
    /// subscribes once, resolves a live (non-CDO) instance of the class, and
    /// navigates to Live Walker (GWorld path). Modal: the dialog closes first.</summary>
    public static event Action<string>? LocateClassInGWorldRequested;

    /// <summary>
    /// Resolve the desktop owner window and show the xref dialog for a field.
    /// No-op if there is no FProperty address, no platform service, or no
    /// owner window. Shared by the Class Struct, Property Search, and
    /// Interesting Properties panels so the owner-resolution lives in one place.
    /// </summary>
    public static async Task ShowForFieldAsync(
        string fieldName, string fieldType, string propAddr,
        IDumpService dump, IPlatformService? platform)
    {
        if (string.IsNullOrEmpty(propAddr) || propAddr == "0x0" || platform == null)
            return;
        if (Avalonia.Application.Current?.ApplicationLifetime is not
            Avalonia.Controls.ApplicationLifetimes.IClassicDesktopStyleApplicationLifetime desktop
            || desktop.MainWindow is not { } owner)
            return;
        var dialog = new PropertyXrefDialog(fieldName, fieldType, propAddr, dump, platform);
        await dialog.ShowDialog(owner);
    }

    /// <summary>
    /// Show the dialog in CLASS mode: which UFunctions take <paramref name="classAddr"/>
    /// (a UClass / UScriptStruct) as a parameter or return value
    /// (find_functions_by_class). Reflection-based, so native functions are
    /// included. Shared by the Instances and Classes surfaces.
    /// </summary>
    public static async Task ShowForClassAsync(
        string className, string classAddr,
        IDumpService dump, IPlatformService? platform)
    {
        if (string.IsNullOrEmpty(classAddr) || classAddr == "0x0" || platform == null)
            return;
        if (Avalonia.Application.Current?.ApplicationLifetime is not
            Avalonia.Controls.ApplicationLifetimes.IClassicDesktopStyleApplicationLifetime desktop
            || desktop.MainWindow is not { } owner)
            return;
        var dialog = new PropertyXrefDialog(className, classAddr, dump, platform);
        await dialog.ShowDialog(owner);
    }

    public PropertyXrefDialog(string fieldName, string fieldType, string propAddr,
                              IDumpService dump, IPlatformService platform)
        : this(dump, platform, classMode: false,
               fieldName: fieldName ?? "", propAddr: propAddr ?? "", classAddr: "",
               title: $"Functions using field: {fieldName ?? ""}",
               targetText: $"{fieldType} {fieldName}  @ {propAddr}",
               caveat: "Note: Blueprint/script functions only. Native (C++) functions have no bytecode "
                     + "and cannot be detected here — an empty result on an engine field is expected.")
    { }

    private PropertyXrefDialog(string className, string classAddr,
                               IDumpService dump, IPlatformService platform)
        : this(dump, platform, classMode: true,
               fieldName: className ?? "", propAddr: "", classAddr: classAddr ?? "",
               title: $"Functions taking class: {className ?? ""}",
               targetText: $"class {className}  @ {classAddr}",
               caveat: "Reflection scan of UFunction parameters — finds functions that take this "
                     + "class/struct as a parameter or return value (native functions included). "
                     + "Functions that only touch the class via native machine code are not listed.")
    { }

    private PropertyXrefDialog(IDumpService dump, IPlatformService platform, bool classMode,
                               string fieldName, string propAddr, string classAddr,
                               string title, string targetText, string caveat)
    {
        _fieldName = fieldName;
        _propAddr = propAddr;
        _classAddr = classAddr;
        _classMode = classMode;
        _dump = dump;
        _platform = platform;

        Title = title;
        Width = 860;
        MinWidth = 560;
        Height = 520;
        MinHeight = 320;
        WindowStartupLocation = WindowStartupLocation.CenterOwner;
        CanResize = true;
        Background = new SolidColorBrush(Color.Parse("#1E1E1E"));

        var root = new DockPanel { Margin = new Thickness(12) };

        // === Top: target + controls ===
        var topRow = new Grid
        {
            ColumnDefinitions = new ColumnDefinitions("*,8,Auto,8,Auto"),
            Margin = new Thickness(0, 0, 0, 8),
        };

        var targetLbl = new TextBlock
        {
            Text = targetText,
            Foreground = new SolidColorBrush(Color.Parse("#DCDCAA")),
            FontSize = 12,
            VerticalAlignment = VerticalAlignment.Center,
            TextTrimming = TextTrimming.CharacterEllipsis,
        };
        Grid.SetColumn(targetLbl, 0);
        topRow.Children.Add(targetLbl);

        _gameOnlyBox = new CheckBox
        {
            Content = "Game only",
            IsChecked = true,
            Foreground = new SolidColorBrush(Color.Parse("#D4D4D4")),
            FontSize = 12,
            VerticalAlignment = VerticalAlignment.Center,
        };
        Grid.SetColumn(_gameOnlyBox, 2);
        topRow.Children.Add(_gameOnlyBox);
        ToolTip.SetTip(_gameOnlyBox, "Restrict the scan to game (non-engine) classes.");

        _btnRefresh = new Button { Content = "Refresh", Padding = new Thickness(10, 4) };
        _btnRefresh.Click += async (_, _) => await RunScanAsync();
        Grid.SetColumn(_btnRefresh, 4);
        topRow.Children.Add(_btnRefresh);
        ToolTip.SetTip(_btnRefresh, "Re-run the scan.");

        DockPanel.SetDock(topRow, Dock.Top);
        root.Children.Add(topRow);

        // === Status (under top row) ===
        _statusLabel = new TextBlock
        {
            Text = "Scanning…",
            Foreground = new SolidColorBrush(Color.Parse("#808080")),
            FontSize = 11,
            Margin = new Thickness(0, 0, 0, 6),
            TextWrapping = TextWrapping.Wrap,
        };
        DockPanel.SetDock(_statusLabel, Dock.Top);
        root.Children.Add(_statusLabel);

        // === Footer: native-coverage caveat + buttons ===
        var caveatBlock = new TextBlock
        {
            Text = caveat,
            Foreground = new SolidColorBrush(Color.Parse("#7A7A7A")),
            FontSize = 10,
            TextWrapping = TextWrapping.Wrap,
            Margin = new Thickness(0, 8, 0, 0),
        };
        DockPanel.SetDock(caveatBlock, Dock.Bottom);
        root.Children.Add(caveatBlock);

        var btnRow = new StackPanel
        {
            Orientation = Orientation.Horizontal,
            HorizontalAlignment = HorizontalAlignment.Right,
            Margin = new Thickness(0, 8, 0, 0),
        };
        // Disassemble in CE: resolve UFunction->Func via the DLL, then jump CE's
        // disassembler there + drop a labeled address-list row. Shown but disabled
        // when no AOBMaker bridge is available.
        _btnDisasm = new Button
        {
            Content = "⚙ Disassemble in CE",
            Padding = new Thickness(10, 6),
            Margin = new Thickness(0, 0, 8, 0),
            IsEnabled = false,   // enabled on selection + when AOBMaker is connected
        };
        _btnDisasm.Click += OnDisassembleClicked;
        // Opens the tooltip on the greyed-out button too: while the plugin is out of reach, that tooltip is what
        // says why. SyncDisasmButton sets its text.
        ToolTip.SetShowOnDisabled(_btnDisasm, true);
        btnRow.Children.Add(_btnDisasm);

        _btnScript = new Button
        {
            Content = Res.Get("str.Script.Open"),
            Padding = new Thickness(10, 6),
            Margin = new Thickness(0, 0, 8, 0),
            IsEnabled = false,
        };
        _btnScript.Click += async (_, _) =>
        {
            // Filtered by the field, so that the listing opens on the statements this row counts.
            if (_grid.SelectedItem is PropertyXrefMatch x)
                await FunctionScriptDialog.ShowForFunctionAsync(
                    x.FunctionName, x.FunctionAddress, _dump, _platform, _classMode ? "" : FunctionScriptListing.FieldFilter(_fieldName), this);
        };
        btnRow.Children.Add(_btnScript);
        ToolTip.SetTip(_btnScript, Res.Get("str.Tip.Script.Open"));

        // Locate the selected row's owning class in GWorld (resolve a live
        // instance + switch to Live Walker). Modal: close before navigating.
        _btnLocate = new Button
        {
            Content = "🌍 Locate class",
            Padding = new Thickness(10, 6),
            Margin = new Thickness(0, 0, 8, 0),
            IsEnabled = false,
        };
        _btnLocate.Click += OnLocateClicked;
        btnRow.Children.Add(_btnLocate);
        ToolTip.SetTip(_btnLocate, "Find a live (non-CDO) instance of the selected row's owning "
            + "class and show its path from GWorld in Live Walker.");

        _btnCopy = new Button
        {
            Content = "Copy function path",
            Padding = new Thickness(12, 6),
            Margin = new Thickness(0, 0, 8, 0),
            IsEnabled = false,
        };
        _btnCopy.Click += OnCopyClicked;
        btnRow.Children.Add(_btnCopy);
        ToolTip.SetTip(_btnCopy, "Copy the selected function's full path to the clipboard.");

        _btnClose = new Button { Content = "Close", Padding = new Thickness(14, 6) };
        _btnClose.Click += (_, _) => Close();
        btnRow.Children.Add(_btnClose);
        ToolTip.SetTip(_btnClose, "Close this dialog.");

        DockPanel.SetDock(btnRow, Dock.Bottom);
        root.Children.Add(btnRow);

        // === Center: xref grid ===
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
        _grid.Columns.Add(new DataGridTemplateColumn
        {
            Header = "Kind",
            Width = new DataGridLength(90),
            SortMemberPath = nameof(PropertyXrefMatch.Kind),
            CellTemplate = new FuncDataTemplate<PropertyXrefMatch>(
                (x, _) => new TextBlock
                {
                    Text = x?.Kind ?? "",
                    VerticalAlignment = VerticalAlignment.Center,
                    Margin = new Thickness(4, 0),
                }, supportsRecycling: false),
        });
        _grid.Columns.Add(new DataGridTemplateColumn
        {
            Header = "Refs",
            Width = new DataGridLength(60),
            SortMemberPath = nameof(PropertyXrefMatch.Occurrences),
            CellTemplate = new FuncDataTemplate<PropertyXrefMatch>(
                (x, _) => new TextBlock
                {
                    Text = x?.Occurrences.ToString() ?? "",
                    VerticalAlignment = VerticalAlignment.Center,
                    Margin = new Thickness(4, 0),
                }, supportsRecycling: false),
        });
        _grid.Columns.Add(new DataGridTemplateColumn
        {
            Header = "Access",
            Width = new DataGridLength(90),
            SortMemberPath = nameof(PropertyXrefMatch.WriteCount),
            CellTemplate = new FuncDataTemplate<PropertyXrefMatch>(
                (x, _) => new TextBlock
                {
                    Text = x?.AccessSummary ?? "",
                    // Writes stand out (orange); pure reads stay muted.
                    Foreground = new SolidColorBrush(Color.Parse(
                        (x?.WriteCount ?? 0) > 0 ? "#E0A050" : "#808080")),
                    VerticalAlignment = VerticalAlignment.Center,
                    Margin = new Thickness(4, 0),
                }, supportsRecycling: false),
        });
        _grid.Columns.Add(new DataGridTemplateColumn
        {
            Header = "Owner Class",
            Width = new DataGridLength(220),
            SortMemberPath = nameof(PropertyXrefMatch.OwnerClassName),
            CellTemplate = new FuncDataTemplate<PropertyXrefMatch>(
                (x, _) => new TextBlock
                {
                    Text = x?.OwnerClassName ?? "",
                    VerticalAlignment = VerticalAlignment.Center,
                    Margin = new Thickness(4, 0),
                }, supportsRecycling: false),
        });
        _grid.Columns.Add(new DataGridTemplateColumn
        {
            Header = "Event",
            Width = new DataGridLength(160),
            SortMemberPath = nameof(PropertyXrefMatch.EventName),
            CellTemplate = new FuncDataTemplate<PropertyXrefMatch>(
                (x, _) => new TextBlock
                {
                    Text = x?.EventName ?? "",
                    Foreground = new SolidColorBrush(Color.Parse("#C586C0")),
                    VerticalAlignment = VerticalAlignment.Center,
                    Margin = new Thickness(4, 0),
                    TextTrimming = TextTrimming.CharacterEllipsis,
                }, supportsRecycling: false),
        });
        _grid.Columns.Add(new DataGridTemplateColumn
        {
            Header = "Function",
            Width = new DataGridLength(1, DataGridLengthUnitType.Star),
            SortMemberPath = nameof(PropertyXrefMatch.FunctionFullName),
            CellTemplate = new FuncDataTemplate<PropertyXrefMatch>(
                (x, _) => new TextBlock
                {
                    Text = x?.FunctionFullName ?? "",
                    VerticalAlignment = VerticalAlignment.Center,
                    Margin = new Thickness(4, 0),
                }, supportsRecycling: false),
        });
        // AOT-safe sort comparers. This grid is built from DataGridTemplateColumns, which have no
        // column-level Binding to root a SortMemberPath, so the trimmed build drops the reflection
        // metadata Avalonia's default sort reads and a header without a comparer does not sort.
        // Same rule and same helper as the XAML panels (Helpers/DataGridSortComparers.cs class doc).
        _grid.WireSortComparers(XrefSortComparers);
        _grid.SelectionChanged += (_, _) =>
        {
            bool has = _grid.SelectedItem is PropertyXrefMatch;
            _btnCopy.IsEnabled = has;
            SyncDisasmButton();
            _btnScript.IsEnabled = has;
            _btnLocate.IsEnabled = has;
        };
        SyncDisasmButton();
        _grid.OnRowDoubleTapped(() => OnCopyClicked(null, null!));

        root.Children.Add(_grid);

        Content = root;

        Opened += async (_, _) => await RunScanAsync();
        Opened += async (_, _) => await ProbeAobMakerAsync();
    }

    // The bridge's flag is a cache that a probe or a push re-learns, and this modal dialog keeps the main window's
    // ⟳ out of reach, so the dialog probes once as it opens and then re-sets the button: reopening the dialog checks
    // the plugin again, which the greyed button's tooltip says. The probe is not cancelled when the dialog closes:
    // the bridge would record the cancelled connect as its last failure.
    private async Task ProbeAobMakerAsync()
    {
        if (SharedAobMaker is not { } bridge) return;
        try { await bridge.CheckAvailabilityAsync(); }
        catch (Exception) { /* the button follows whatever flag the bridge kept */ }
        SyncDisasmButton();
    }

    private async Task RunScanAsync()
    {
        var target = _classMode ? _classAddr : _propAddr;
        if (string.IsNullOrEmpty(target) || target == "0x0")
        {
            _statusLabel.Text = _classMode
                ? "No UClass address for this row."
                : "No FProperty address for this field.";
            _statusLabel.Foreground = new SolidColorBrush(Color.Parse("#F44747"));
            return;
        }

        _btnRefresh.IsEnabled = false;
        _statusLabel.Text = _classMode ? "Scanning parameters…" : "Scanning bytecode…";
        _statusLabel.Foreground = new SolidColorBrush(Color.Parse("#808080"));

        try
        {
            var gameOnly = _gameOnlyBox.IsChecked == true;
            var res = _classMode
                ? await _dump.FindFunctionsByClassAsync(_classAddr, gameOnly)
                : await _dump.FindPropertyXrefsAsync(_propAddr, gameOnly);
            _grid.ItemsSource = res.Xrefs;

            // [W3-XREF-CAP] one pure formatter, so the cap and the deadline are pinned by tests.
            _statusLabel.Text = UE5DumpUI.Helpers.XrefFormat.XrefDialogStatus(res, _classMode);
            _statusLabel.Foreground = new SolidColorBrush(Color.Parse(
                res.Xrefs.Count > 0 ? "#4EC9B0" : "#D4D4D4"));
        }
        catch (Exception ex)
        {
            _statusLabel.Text = $"Scan failed: {ex.Message}";
            _statusLabel.Foreground = new SolidColorBrush(Color.Parse("#F44747"));
            _grid.ItemsSource = null;
        }
        finally
        {
            _btnRefresh.IsEnabled = true;
            bool has = _grid.SelectedItem is PropertyXrefMatch;
            _btnCopy.IsEnabled = has;
            SyncDisasmButton();
            _btnScript.IsEnabled = has;
            _btnLocate.IsEnabled = has;
        }
    }

    private async void OnCopyClicked(object? sender, RoutedEventArgs e)
    {
        if (_grid.SelectedItem is not PropertyXrefMatch x || string.IsNullOrEmpty(x.FunctionFullName))
            return;
        bool copied = await _platform.CopyToClipboardAsync(x.FunctionFullName);
        _statusLabel.Text = copied
            ? $"Copied: {x.FunctionFullName}"
            : UE5DumpUI.Helpers.ClipboardConvenience.NotCopiedText(x.FunctionFullName);
        _statusLabel.Foreground = new SolidColorBrush(Color.Parse(copied ? "#4EC9B0" : "#F44747"));
    }

    // The button is enabled for a selected row while the bridge is up and the button's own push is not running. Its
    // tooltip says what the button does, or, while the plugin is out of reach, why, in the bridge's own sentence for
    // its last failure (a busy or refused pipe is not a missing plugin). State and tooltip are set together because a
    // push can change the bridge's flag while the dialog is open.
    private void SyncDisasmButton()
    {
        bool up = SharedAobMaker?.IsAvailable == true;
        _btnDisasm.IsEnabled = up && _grid.SelectedItem is PropertyXrefMatch && !_disasmPushing;
        ToolTip.SetTip(_btnDisasm, up
            ? "Resolve the selected function's native code address (UFunction->Func) and jump "
            + "CE's disassembler to it (also drops a labeled byte-array row in CE's address "
            + "list). Native functions only — Blueprint functions point at the shared "
            + "interpreter and will report no per-function code."
            : Res.Format(KeyDisasmOffTip, AobMakerUnavailable.Text(SharedAobMaker)));
    }

    // "Disassemble in CE": resolve the UFunction's native code entry point
    // (UFunction->Func) via the DLL, then drop a labeled CE address-list row and
    // jump CE's disassembler there. Native funcs land on the execXxx thunk; a BP
    // func has no address of its own, and the status line says so.
    private async void OnDisassembleClicked(object? sender, RoutedEventArgs e)
    {
        if (_grid.SelectedItem is not PropertyXrefMatch x || string.IsNullOrEmpty(x.FunctionAddress)) return;
        var bridge = SharedAobMaker;
        if (bridge == null || !bridge.IsAvailable)
        {
            // ⛔ NOT a bare `return` — that is a click that does nothing, says nothing, and
            // leaves the previous status line standing. The button is normally disabled in this
            // state (`SyncDisasmButton` gates it on the same cached flag), so the guard reads defensive; but
            // `IsAvailable` is a CACHE that a probe or a push anywhere in the app can rewrite, and the button
            // follows it when SyncDisasmButton runs. A probe or push still in flight when SyncDisasmButton last
            // ran can turn the flag false after it, over a button left enabled. Killing Cheat Engine with the
            // dialog up does not by itself clear the flag: the click passes this guard, the push fails, and the
            // refusal branch below says so.
            //
            // Reporting it makes the failure visible to a user AND testable. Same colour and
            // shape as the refusal branch below, different wording because nothing was
            // attempted: there is no push for CE to have refused.
            _statusLabel.Text = "Cheat Engine is not reachable — nothing was pushed. The "
                              + "connection was open when this dialog was opened; reopen it "
                              + "after restarting Cheat Engine with the AOBMaker plugin.";
            _statusLabel.Foreground = new SolidColorBrush(Color.Parse("#F44747"));
            // The button the stale flag left enabled greys out, and its tooltip gives the bridge's reason.
            SyncDisasmButton();
            return;
        }
        _disasmPushing = true;
        _btnDisasm.IsEnabled = false;
        try
        {
            var codeAddr = await _dump.GetFunctionCodeAddrAsync(x.FunctionAddress);
            if (string.IsNullOrEmpty(codeAddr) || codeAddr == "0x0")
            {
                _statusLabel.Text = $"No native code address for {x.FunctionName} "
                                  + "(Blueprint-only function, or UFunction::Func offset not yet detected).";
                _statusLabel.Foreground = new SolidColorBrush(Color.Parse("#E0A050"));
                return;
            }
            var bareHex = codeAddr.Replace("0x", "").Replace("0X", "");
            // ByteArray (8) + showAsHex so the user can right-click → "find what executes".
            //
            // ⛔ BOTH RESULTS ARE LOAD-BEARING. These return Task<bool> and the bridge returns
            // **false** rather than throwing when the CE side is gone or refuses
            // (AobMakerBridgeService: ReconnectAsync fails -> IsAvailable = false -> return
            // false), so the catch below never fires; ignoring them would print the green
            // "Pushed ..." label over a push that never happened.
            //
            // ⚠ The two calls are NOT interchangeable, and the message says which failed: the
            // record is what the user right-clicks, the navigation is what they look at. A
            // record with no navigation is a usable half; a navigation with no record is not.
            var recorded = await bridge.CreateMemoryRecordAsync(
                x.FunctionName + " (code)", bareHex, 8, false, true);
            var navigated = await bridge.NavigateDisassemblerAsync(bareHex);

            if (recorded && navigated)
            {
                _statusLabel.Text = $"Pushed {x.FunctionName} → CE disassembler @ {codeAddr}";
                _statusLabel.Foreground = new SolidColorBrush(Color.Parse("#4EC9B0"));
            }
            else if (recorded)
            {
                _statusLabel.Text = $"Added {x.FunctionName} to the CE table @ {codeAddr}, but "
                                  + "could not open the disassembler there — find the record in "
                                  + "Cheat Engine and browse to it manually.";
                _statusLabel.Foreground = new SolidColorBrush(Color.Parse("#E0A050"));
            }
            else
            {
                _statusLabel.Text = $"CE refused the push for {x.FunctionName} — nothing was "
                                  + "added to the table. Is Cheat Engine still open with the "
                                  + "AOBMaker plugin loaded?";
                _statusLabel.Foreground = new SolidColorBrush(Color.Parse("#F44747"));
            }
        }
        catch (Exception ex)
        {
            _statusLabel.Text = $"CE push failed: {ex.Message}";
            _statusLabel.Foreground = new SolidColorBrush(Color.Parse("#F44747"));
        }
        finally
        {
            _disasmPushing = false;
            SyncDisasmButton();
        }
    }

    // "Locate class": resolve a live instance of the row's owning class in GWorld
    // and switch to Live Walker. Modal dialog: close FIRST so the main window
    // regains focus, then raise the app-global request MainWindow handles.
    private void OnLocateClicked(object? sender, RoutedEventArgs e)
    {
        if (_grid.SelectedItem is not PropertyXrefMatch x || string.IsNullOrEmpty(x.OwnerClassName)) return;
        var cls = x.OwnerClassName;
        Close();
        LocateClassInGWorldRequested?.Invoke(cls);
    }
}
