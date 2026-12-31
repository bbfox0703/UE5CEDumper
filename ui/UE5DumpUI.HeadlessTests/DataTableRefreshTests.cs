using System.Reflection;
using Avalonia.Threading;
using UE5DumpUI.Core;
using UE5DumpUI.Models;
using UE5DumpUI.ViewModels;
using Xunit;
using static UE5DumpUI.HeadlessTests.LiveFuncsLayout;

namespace UE5DumpUI.HeadlessTests;

/// <summary>[DATATABLE-REFRESH-REBUILD] A DataTable's grid ends in the RowMap row the UI adds. A refresh keeps the rows
/// on screen, as it does for any other object, and so the scroll position. Here rather than among the unit tests
/// because the row read lands through the dispatcher.</summary>
public class DataTableRefreshTests
{
    private const string Table = "0x20000";

    /// <summary>One DataTable, whose rows and field value the test moves.</summary>
    internal class TableDump : Canned
    {
        public static int RowCount, Value;
        public static Exception? RowsFail;

        protected override object? Invoke(MethodInfo? method, object?[]? args)
        {
            if (method!.Name == nameof(IDumpService.WalkInstanceAsync))
                return Task.FromResult(new InstanceWalkResult
                {
                    Address = Table, Name = "DT_Loot", ClassName = "DataTable", ClassAddr = "0x900",
                    Fields = new()
                    {
                        new() { Name = "RowStruct", TypeName = "ObjectProperty", Offset = 0x28, Size = 8 },
                        new() { Name = "Version", TypeName = "IntProperty", Offset = 0x30, Size = 4, TypedValue = $"{Value}" },
                    },
                });
            if (method.Name == nameof(IDumpService.WalkDataTableRowsAsync))
                return RowsFail != null
                    ? Task.FromException<DataTableWalkResult>(RowsFail)
                    : Task.FromResult(new DataTableWalkResult
                    {
                        RowCount = RowCount, RowMapOffset = 0x38, RowStructName = "LootRow", Stride = 24, FNameSize = 8,
                        Rows = Enumerable.Range(0, RowCount).Select(i => new DataTableRowInfo { RowName = $"Row{i}" }).ToList(),
                    });
            return base.Invoke(method, args);
        }
    }

    private static LiveWalkerViewModel Opened()
    {
        LoadAppResources();
        (TableDump.RowCount, TableDump.Value, TableDump.RowsFail) = (2, 1, null);
        var vm = new LiveWalkerViewModel(DispatchProxy.Create<IDumpService, TableDump>(),
                                         DispatchProxy.Create<ILoggingService, Canned>(),
                                         DispatchProxy.Create<IPlatformService, Memory>());
        vm.NavigateToAddressCommand.Execute(Table);
        Dispatcher.UIThread.RunJobs();
        Assert.Equal(new[] { "RowStruct", "Version", "RowMap" }, vm.Fields.Select(f => f.Name));
        return vm;
    }

    [Fact]
    public Task A_refresh_keeps_the_rows_and_shows_the_new_values() => Headless.Run(() =>
    {
        var vm = Opened();
        var before = vm.Fields.ToList();
        var said = new List<string?>();
        before[^1].PropertyChanged += (_, e) => said.Add(e.PropertyName);
        (TableDump.RowCount, TableDump.Value) = (3, 7);

        vm.RefreshCommand.Execute(null);
        Dispatcher.UIThread.RunJobs();

        Assert.Equal(before.Count, vm.Fields.Count);
        for (int i = 0; i < before.Count; i++) Assert.Same(before[i], vm.Fields[i]);
        Assert.Equal("7", vm.Fields[1].TypedValue);
        Assert.Equal(3, vm.Fields[^1].DataTableRowCount);
        Assert.Equal(3, vm.Fields[^1].DataTableRowData!.Count);
        Assert.Contains(nameof(LiveFieldValue.DisplayValue), said);
    });

    [Fact]
    public Task Two_refreshes_before_the_rows_arrive_leave_one_RowMap_row() => Headless.Run(() =>
    {
        var vm = Opened();
        vm.RefreshCommand.Execute(null);
        vm.RefreshCommand.Execute(null);
        Dispatcher.UIThread.RunJobs();
        Assert.Equal(new[] { "RowStruct", "Version", "RowMap" }, vm.Fields.Select(f => f.Name));
    });

    [Fact]
    public Task The_RowMap_row_opens_while_a_refresh_still_reads_the_rows() => Headless.Run(() =>
    {
        var vm = Opened();
        vm.RefreshCommand.Execute(null);                             // the row read has not landed yet
        vm.NavigateToContainerCommand.Execute(vm.Fields[^1]);
        Dispatcher.UIThread.RunJobs();
        Assert.StartsWith("DataTable<", vm.CurrentClassName);
        Assert.Equal(2, vm.Fields.Count);                            // the rows, and nothing added to them
    });

    [Fact]
    public Task A_table_emptied_since_can_no_longer_be_opened() => Headless.Run(() =>
    {
        var vm = Opened();
        var said = new List<string?>();
        vm.Fields[^1].PropertyChanged += (_, e) => said.Add(e.PropertyName);
        TableDump.RowCount = 0;                                      // the DLL's own answer is an error; see the next test
        vm.RefreshCommand.Execute(null);
        Dispatcher.UIThread.RunJobs();
        Assert.False(vm.Fields[^1].IsContainerNavigable);
        Assert.Contains(nameof(LiveFieldValue.IsContainerNavigable), said);
    });

    [Fact]
    public Task Rows_that_can_no_longer_be_read_leave_the_grid() => Headless.Run(() =>
    {
        // The DLL finds the RowMap by its rows, so it answers for an emptied table with an error. The rows of the last
        // reading may be freed memory by now: nothing may lead to them.
        var vm = Opened();
        var rowMap = vm.Fields[^1];
        TableDump.RowsFail = new InvalidOperationException("RowMap not found by probing");
        vm.RefreshCommand.Execute(null);
        Dispatcher.UIThread.RunJobs();
        Assert.Equal(new[] { "RowStruct", "Version" }, vm.Fields.Select(f => f.Name));
        vm.NavigateToContainerCommand.Execute(rowMap);
        Dispatcher.UIThread.RunJobs();
        Assert.Equal("DataTable", vm.CurrentClassName);

        TableDump.RowsFail = null;                                   // ...and it is back once it has rows again
        vm.RefreshCommand.Execute(null);
        Dispatcher.UIThread.RunJobs();
        Assert.Equal(new[] { "RowStruct", "Version", "RowMap" }, vm.Fields.Select(f => f.Name));
    });

    [Fact]
    public Task A_failed_read_for_a_table_left_since_touches_nothing() => Headless.Run(() =>
    {
        var vm = Opened();
        TableDump.RowsFail = new InvalidOperationException("RowMap not found by probing");
        vm.RefreshCommand.Execute(null);                             // fails, and has not landed yet
        vm.NavigateToContainerCommand.Execute(vm.Fields[^1]);
        Dispatcher.UIThread.RunJobs();
        Assert.StartsWith("DataTable<", vm.CurrentClassName);
        Assert.Equal(2, vm.Fields.Count);
    });
}
