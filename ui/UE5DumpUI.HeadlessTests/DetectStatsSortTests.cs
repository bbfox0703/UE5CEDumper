using Avalonia.Controls;
using UE5DumpUI.Models;
using UE5DumpUI.Services;
using UE5DumpUI.Views;
using Xunit;
using static UE5DumpUI.HeadlessTests.LiveFuncsLayout;

namespace UE5DumpUI.HeadlessTests;

/// <summary>[DETECT-SORT-THREE-STATES] Detect Stats' first column shows three states, and sorts them apart: a field
/// nobody checked is not a guess.</summary>
public class DetectStatsSortTests
{
    private static DetectedStat Stat(bool confirmed, bool probed) => new()
    {
        Match = new PropertySearchMatch { ClassName = "C", PropName = "P", PropType = "FloatProperty" },
        Category = PropertyCategory.Other, BaseScore = 1, Confidence = 1, IsConfirmed = confirmed, WasProbed = probed,
    };

    [Fact]
    public Task The_badge_column_groups_its_three_states() => Headless.Run(() =>
    {
        LoadAppResources();
        var column = new DetectStatsPanel().FindControl<DataGrid>("DetectGrid")!.Columns[0];
        var comparer = column.CustomSortComparer;
        Assert.NotNull(comparer);
        DetectedStat confirmed = Stat(true, true), guess = Stat(false, true), unchecked_ = Stat(false, false);
        var mixed = new List<DetectedStat> { unchecked_, confirmed, guess, unchecked_, confirmed, guess };
        var sorted = mixed.OrderByDescending(s => (object)s, Comparer<object>.Create(comparer!.Compare)).ToList();
        Assert.Equal(new[] { confirmed, confirmed, guess, guess, unchecked_, unchecked_ }, sorted);
    });
}
