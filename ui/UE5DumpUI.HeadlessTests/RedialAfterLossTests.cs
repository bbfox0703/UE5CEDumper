using System.Diagnostics;
using System.Reflection;
using System.Text.Json.Nodes;
using Avalonia.Threading;
using UE5DumpUI.Core;
using UE5DumpUI.Models;
using UE5DumpUI.ViewModels;
using Xunit;
using static UE5DumpUI.HeadlessTests.LiveFuncsLayout;

namespace UE5DumpUI.HeadlessTests;

/// <summary>[LAND-UI-RECONNECT] A second copy of the dumper that takes a game over drops every client of the first and
/// serves the same pipe name a moment later. A connection that was lost, not closed, is dialled again when that game's
/// pipe is there again: once, and never against what the user does meanwhile.</summary>
public class RedialAfterLossTests
{
    private const int Game = 100, OtherGame = 200;

    private sealed class Pipe : IPipeClient
    {
        public List<string> Dialed { get; } = new();
        public string Name { get; private set; } = "";
        public bool IsConnected { get; private set; }
        public event Action<bool>? ConnectionStateChanged;
        public event Action<JsonObject>? EventReceived { add { } remove { } }
        public event Action<PipeLogEntry>? Activity { add { } remove { } }
        public event Action<bool>? GameThreadStalledChanged { add { } remove { } }

        /// <summary>The DLL closes the connection.</summary>
        public void Lose() => Move(false);

        /// <summary>How many of the next dials find no free instance.</summary>
        public int Refuse;

        /// <summary>The next dial waits for this.</summary>
        public TaskCompletionSource? Hold;

        public async Task ConnectAsync(string pipeName, CancellationToken ct = default)
        {
            Dialed.Add(pipeName);
            if (Hold is { } hold)
            {
                Hold = null;
                await hold.Task;
            }
            if (Refuse > 0)
            {
                Refuse--;
                throw new TimeoutException();
            }
            Name = pipeName;
            Move(true);
        }

        public Task DisconnectAsync()
        {
            Move(false);
            return Task.CompletedTask;
        }

        private void Move(bool connected)
        {
            if (IsConnected == connected) return;
            IsConnected = connected;
            ConnectionStateChanged?.Invoke(connected);
        }

        public Task<JsonObject> SendAsync(JsonObject request, CancellationToken ct = default)
            => Task.FromResult(new JsonObject());
        public void Dispose() { }
    }

    private sealed class Platform : IPlatformService
    {
        public volatile string[] Pipes = Array.Empty<string>();

        /// <summary>Closed, a listing waits, as a slow one or an open picker would.</summary>
        public ManualResetEventSlim Listing { get; } = new(true);

        public IReadOnlyList<string>? ListNamedPipes()
        {
            Listing.Wait(5000);
            return Pipes;
        }
        public bool TryAcquireSingleInstance() => true;
        public void ReleaseSingleInstance() { }
        public string GetAppDataPath() => "";
        public string GetLogDirectoryPath() => "";
        public Task<bool> CopyToClipboardAsync(string text) => Task.FromResult(true);
        public Task RevealInExplorerAsync(string path) => Task.CompletedTask;
        public string GetMachineName() => "test";
        public void CloseImeForWindow(IntPtr windowHandle) { }
        public Task<string?> ShowSaveFileDialogAsync(string defaultFileName, string filterName, string filterExtension)
            => Task.FromResult<string?>(null);
    }

    /// <summary>A DLL not scanned yet, which keeps Connect on its shortest path; it answers with the pid of the pipe the
    /// connection reached.</summary>
    internal class Dll : Canned
    {
        internal static Func<int> Pid = () => 0;
        protected override object? Invoke(MethodInfo? method, object?[]? args)
            => method!.Name == "InitAsync"
                ? Task.FromResult(new EngineState { ProcessId = Pid(), GObjectsAddr = "0x0" })
                : base.Invoke(method, args);
    }

    private static string NameOf(int pid) => "UE5DumpBfx_" + pid;

    private static (MainWindowViewModel main, Pipe pipe, Platform platform) Connected()
    {
        LoadAppResources();
        var pipe = new Pipe();
        var platform = new Platform { Pipes = [NameOf(Game)] };
        Dll.Pid = () => int.Parse(pipe.Name["UE5DumpBfx_".Length..]);
        var main = new MainWindowViewModel(pipe, DispatchProxy.Create<IDumpService, Dll>(),
                                           DispatchProxy.Create<ILoggingService, Canned>(), platform,
                                           proxyDeploy: DispatchProxy.Create<IProxyDeployService, Canned>(),
                                           experimentalGate: new SwitchGate(false));
        main.ConnectCommand.ExecuteAsync(Game);
        Assert.True(Until(() => main.IsConnected && !main.ConnectCommand.IsRunning), "the first connect did not land");
        Dispatcher.UIThread.RunJobs();
        return (main, pipe, platform);
    }

    /// <summary>Runs the UI thread's jobs until <paramref name="done"/> holds; false after <paramref name="ms"/>.</summary>
    private static bool Until(Func<bool> done, int ms = 6000)
    {
        var clock = Stopwatch.StartNew();
        while (clock.ElapsedMilliseconds < ms)
        {
            Dispatcher.UIThread.RunJobs();
            if (done()) return true;
            Thread.Sleep(10);
        }
        return false;
    }

    [Fact]
    public Task A_lost_connection_is_dialled_again_when_its_pipe_is_served_again() => Headless.Run(() =>
    {
        var (main, pipe, platform) = Connected();
        platform.Pipes = [];
        pipe.Lose();
        Assert.True(Until(() => !main.IsConnected));
        Until(() => false, 300);
        Assert.Single(pipe.Dialed);          // nobody serves the name: nothing to dial
        platform.Pipes = [NameOf(Game)];
        Assert.True(Until(() => main.IsConnected), "the pipe came back and the UI did not dial it");
        Until(() => false, 300);
        Assert.Equal([NameOf(Game), NameOf(Game)], pipe.Dialed);
        Assert.NotEqual("Disconnected", main.StatusText);
        Assert.Null(main.ErrorMessage);
        main.Dispose();
    });

    [Fact]
    public Task A_connection_the_user_closed_is_not_dialled_again() => Headless.Run(() =>
    {
        var (main, pipe, _) = Connected();
        main.DisconnectCommand.ExecuteAsync(null);
        Assert.True(Until(() => !main.IsConnected));
        Until(() => false, 1500);
        Assert.Single(pipe.Dialed);
        main.Dispose();
    });

    [Fact]
    public Task Connecting_to_another_game_meanwhile_ends_the_wait() => Headless.Run(() =>
    {
        var (main, pipe, platform) = Connected();
        platform.Pipes = [NameOf(OtherGame)];
        pipe.Lose();
        Assert.True(Until(() => !main.IsConnected));
        main.ConnectCommand.ExecuteAsync(OtherGame);
        Assert.True(Until(() => main.IsConnected));
        platform.Pipes = [NameOf(Game), NameOf(OtherGame)];
        Until(() => false, 1500);
        Assert.Equal([NameOf(Game), NameOf(OtherGame)], pipe.Dialed);
        main.Dispose();
    });

    [Fact]
    public Task Lost_while_another_game_is_already_being_connected_that_game_is_kept() => Headless.Run(() =>
    {
        var (main, pipe, platform) = Connected();
        platform.Listing.Reset();
        main.ConnectCommand.ExecuteAsync(OtherGame);
        pipe.Lose();
        Assert.True(Until(() => !main.IsConnected));
        platform.Pipes = [NameOf(Game), NameOf(OtherGame)];
        platform.Listing.Set();
        Assert.True(Until(() => main.IsConnected));
        Until(() => false, 1500);
        Assert.Equal([NameOf(Game), NameOf(OtherGame)], pipe.Dialed);
        main.Dispose();
    });

    [Fact]
    public Task A_dial_that_meets_the_pipe_still_closing_is_tried_again() => Headless.Run(() =>
    {
        var (main, pipe, _) = Connected();
        pipe.Refuse = 1;
        pipe.Lose();
        Assert.True(Until(() => pipe.Dialed.Count == 3 && main.IsConnected), "one refused dial ended it");
        Assert.Null(main.ErrorMessage);
        main.Dispose();
    });

    [Fact]
    public Task A_pipe_that_refuses_every_dial_is_left_silently() => Headless.Run(() =>
    {
        var (main, pipe, _) = Connected();
        pipe.Refuse = 100;
        pipe.Lose();
        Assert.True(Until(() => pipe.Dialed.Count == 4), "it stopped before its third dial");
        Until(() => false, 1500);
        Assert.Equal(4, pipe.Dialed.Count);
        Assert.Equal("Disconnected", main.StatusText);
        Assert.Null(main.ErrorMessage);
        main.Dispose();
    });

    [Fact]
    public Task A_connect_after_an_injection_waits_for_the_dial_under_way() => Headless.Run(() =>
    {
        var (main, pipe, platform) = Connected();
        platform.Pipes = [NameOf(Game), NameOf(OtherGame)];
        var dial = pipe.Hold = new TaskCompletionSource();
        pipe.Lose();
        Assert.True(Until(() => pipe.Dialed.Count == 2), "the loss was not dialled again");
        main.ProxyDeploy!.RequestConnectAsync!(OtherGame);
        Until(() => false, 300);
        Assert.Equal(2, pipe.Dialed.Count);      // two dials at once would share one pipe client
        dial.SetResult();
        Assert.True(Until(() => pipe.Dialed.Count == 3 && main.IsConnected && !main.ConnectCommand.IsRunning));
        Assert.Equal(NameOf(OtherGame), pipe.Name);
        Assert.NotEqual("Disconnected", main.StatusText);
        main.Dispose();
    });

    [Fact]
    public Task Disconnect_pressed_while_it_waits_ends_the_wait() => Headless.Run(() =>
    {
        var (main, pipe, platform) = Connected();
        platform.Pipes = [];
        pipe.Lose();
        Assert.True(Until(() => !main.IsConnected));
        main.DisconnectCommand.ExecuteAsync(null);
        Until(() => false, 50);
        platform.Pipes = [NameOf(Game)];
        Until(() => false, 1500);
        Assert.Single(pipe.Dialed);
        main.Dispose();
    });

    [Fact]
    public Task A_connection_lost_again_at_once_is_left_to_the_user() => Headless.Run(() =>
    {
        var (main, pipe, _) = Connected();
        pipe.Lose();
        Assert.True(Until(() => pipe.Dialed.Count == 2 && main.IsConnected), "the first loss was not dialled again");
        pipe.Lose();
        Assert.True(Until(() => !main.IsConnected));
        Until(() => false, 1500);
        Assert.Equal(2, pipe.Dialed.Count);
        main.Dispose();
    });

    [Fact]
    public Task A_closed_window_dials_nothing() => Headless.Run(() =>
    {
        var (main, pipe, _) = Connected();
        pipe.Lose();
        Assert.True(Until(() => !main.IsConnected));
        main.Dispose();
        Until(() => false, 1500);
        Assert.Single(pipe.Dialed);
    });

    /// <summary>[CLOSED-WINDOW-LOSS-2026-12-31] The window goes first and the pipe client after it, so the loss is still
    /// reported to a view model that has given its resources back.</summary>
    [Fact]
    public Task A_loss_after_the_window_closed_changes_nothing() => Headless.Run(() =>
    {
        var (main, pipe, _) = Connected();
        main.Dispose();
        pipe.Lose();
        Assert.Null(Record.Exception(() => Until(() => false, 100)));
        Assert.True(main.IsConnected);
    });
}
