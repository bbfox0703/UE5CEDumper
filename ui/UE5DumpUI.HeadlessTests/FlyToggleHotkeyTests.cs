using System.Reflection;
using Avalonia.Threading;
using UE5DumpUI.Core;
using UE5DumpUI.Models;
using UE5DumpUI.Services;
using UE5DumpUI.ViewModels;
using Xunit;
using static UE5DumpUI.HeadlessTests.LiveFuncsLayout;

namespace UE5DumpUI.HeadlessTests;

/// <summary>[EXPOFF-ROUND3-PAUSED] The Fly hotkey, pressed as the OS presses it: on another thread, so what it does is
/// posted to the UI thread. One press starts a flight, the next ends it, and with the experimental features off it
/// sends nothing.</summary>
public class FlyToggleHotkeyTests
{
    internal class Dll : Canned
    {
        internal static readonly List<bool> Asked = new();
        protected override object? Invoke(MethodInfo? method, object?[]? args)
        {
            if (method!.Name == "FlySetAsync")
            {
                if (args![0] is bool on) Asked.Add(on);
                bool flying = Asked.Count > 0 && Asked[^1];
                return Task.FromResult(new FlyStatus { HasCmc = true, Active = flying, State = flying ? 1 : 0 });
            }
            if (method.Name == "FlyGetStateAsync")
                return Task.FromResult(new FlyStatus { HasCmc = true });
            return base.Invoke(method, args);
        }
    }

    private sealed class Hotkeys : IGlobalHotkeyService
    {
        public Action? Fly { get; private set; }
        public IGlobalHotkeyRegistration? RegisterCursorHotkey(Action onPressed) => null;
        public IGlobalHotkeyRegistration? RegisterSpecific(uint modifiers, uint vk, string label, Action onPressed)
        {
            Fly = onPressed;
            return new Held(label);
        }
        private sealed class Held(string label) : IGlobalHotkeyRegistration
        {
            public string Label => label;
            public void Dispose() { }
        }
    }

    private sealed class Platform(string dir) : IPlatformService
    {
        public bool TryAcquireSingleInstance() => true;
        public void ReleaseSingleInstance() { }
        public string GetAppDataPath() => dir;
        public string GetLogDirectoryPath() => dir;
        public Task<bool> CopyToClipboardAsync(string text) => Task.FromResult(true);
        public Task RevealInExplorerAsync(string path) => Task.CompletedTask;
        public string GetMachineName() => "test";
        public void CloseImeForWindow(IntPtr windowHandle) { }
        public Task<string?> ShowSaveFileDialogAsync(string defaultFileName, string filterName, string filterExtension)
            => Task.FromResult<string?>(null);
    }

    [Fact]
    public Task Each_press_toggles_the_flight_and_an_untick_silences_it() => Headless.Run(() =>
    {
        LoadAppResources();
        Dll.Asked.Clear();
        var dir = Path.Combine(Path.GetTempPath(), "UE5DumpFlyKey_" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(dir);
        try
        {
            var platform = new Platform(dir);
            new TeleportHotkeyStore(platform).Save(new Dictionary<string, TeleportHotkeyBinding>
            {
                ["fly_toggle"] = new TeleportHotkeyBinding(HotkeyModifiers.Control, 0x77 /*F8*/),
            });
            var keys = new Hotkeys();
            var gate = new SwitchGate(true);
            using var vm = new TeleportViewModel(DispatchProxy.Create<IDumpService, Dll>(),
                DispatchProxy.Create<ILoggingService, Canned>(), platform, aobMaker: null, globalHotkeys: keys,
                experimentalGate: gate);
            vm.SetConnected(true);
            Dispatcher.UIThread.RunJobs();
            Assert.NotNull(keys.Fly);

            Press(keys);
            Assert.Equal([true], Dll.Asked);
            Press(keys);
            Assert.Equal([true, false], Dll.Asked);

            gate.IsEnabled = false;
            Dispatcher.UIThread.RunJobs();
            Dll.Asked.Clear();
            Press(keys);
            Assert.Empty(Dll.Asked);
        }
        finally { Directory.Delete(dir, recursive: true); }
    });

    private static void Press(Hotkeys keys)
    {
        var os = new Thread(() => keys.Fly!());
        os.Start();
        os.Join();
        for (int i = 0; i < 40; i++)
        {
            Dispatcher.UIThread.RunJobs();
            Thread.Sleep(10);
        }
    }
}
