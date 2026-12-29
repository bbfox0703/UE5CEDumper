using System.Reflection;
using Avalonia.Threading;
using UE5DumpUI.Core;
using UE5DumpUI.ViewModels;
using Xunit;
using static UE5DumpUI.HeadlessTests.LiveFuncsLayout;

namespace UE5DumpUI.HeadlessTests;

/// <summary>[STALL-BANNER-AFTER-DISCONNECT] The paused-game banner belongs to a connection: a level one lane still
/// reports while the client disconnects must not put it back, since the next connect reports a running game as no
/// change at all.</summary>
public class StalledBannerTests
{
    private static (MainWindowViewModel main, ExperimentalCheckboxTests.StatePipe pipe) Connected()
    {
        LoadAppResources();
        var pipe = new ExperimentalCheckboxTests.StatePipe();
        var main = new MainWindowViewModel(pipe, DispatchProxy.Create<IDumpService, Canned>(),
                                           DispatchProxy.Create<ILoggingService, Canned>(),
                                           new ExperimentalCheckboxTests.BlankPlatform(), experimentalGate: new SwitchGate(false));
        pipe.Raise(true);
        Dispatcher.UIThread.RunJobs();
        return (main, pipe);
    }

    [Fact]
    public Task A_stall_reported_after_the_disconnect_shows_no_banner() => Headless.Run(() =>
    {
        var (main, pipe) = Connected();
        pipe.Raise(false);
        pipe.RaiseStalled(true);
        Dispatcher.UIThread.RunJobs();
        Assert.False(main.GameThreadStalled);
        pipe.Raise(true);
        Dispatcher.UIThread.RunJobs();
        Assert.False(main.GameThreadStalled);
        main.Dispose();
    });

    [Fact]
    public Task A_stall_while_connected_shows_and_ends() => Headless.Run(() =>
    {
        var (main, pipe) = Connected();
        pipe.RaiseStalled(true);
        Dispatcher.UIThread.RunJobs();
        Assert.True(main.GameThreadStalled);
        pipe.RaiseStalled(false);
        Dispatcher.UIThread.RunJobs();
        Assert.False(main.GameThreadStalled);
        main.Dispose();
    });
}
