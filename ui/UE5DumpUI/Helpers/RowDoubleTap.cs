using Avalonia;
using Avalonia.Controls;
using Avalonia.Input;
using Avalonia.VisualTree;

namespace UE5DumpUI.Helpers;

/// <summary>
/// A list's double-click that means "take this row". The control raises it for a press anywhere inside itself -- a
/// header, a scroll bar, the space below the rows -- where the selected row is not what was clicked.
/// [PICKER-DOUBLECLICK-OFF-ROW]
/// </summary>
internal static class RowDoubleTap
{
    public static void OnRowDoubleTapped(this ListBox list, Action take) => Wire<ListBoxItem>(list, take);
    public static void OnRowDoubleTapped(this DataGrid grid, Action take) => Wire<DataGridRow>(grid, take);

    private static void Wire<TRow>(InputElement control, Action take) where TRow : Visual
        => control.DoubleTapped += (_, e) =>
        {
            if ((e.Source as Visual)?.FindAncestorOfType<TRow>(includeSelf: true) != null) take();
        };
}
