using System.IO.Pipes;
using System.Text;
using System.Text.Json;
using System.Text.Json.Nodes;
using UE5DumpUI.Core;
using UE5DumpUI.Services;
using UE5DumpUI.ViewModels;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// [AOBM-DEDUP-TABLE] Pressing a push button twice put every record into the Cheat Engine table twice. AOBMaker's CE
/// plugin (build 176 on) can leave a record alone when one of the same description is already in the same folder, and
/// says so; an older plugin ignores the request field and makes the copy.
///
/// <para>These drive the real view models over the real bridge, against a plugin that keeps an address list and
/// follows AOBMaker's docs/API-CEPlugin.md: one request per connection, the description compared exactly and nothing
/// else, no error for a field it does not know.</para>
/// </summary>
public class AobMakerSkipExistingTests : IDisposable
{
    private readonly string _dir = Path.Combine(Path.GetTempPath(), $"UE5DumpSkip_{Guid.NewGuid():N}");

    public AobMakerSkipExistingTests() => Directory.CreateDirectory(_dir);

    public void Dispose()
    {
        try { Directory.Delete(_dir, recursive: true); } catch { /* best effort */ }
    }

    // ---- Add action records ----

    [Fact]
    public async Task Add_action_records_pressed_twice_leaves_one_copy_of_each()
    {
        await using var ce = new FakeCe(canSkip: true);
        var vm = Teleport(ce);

        await vm.AddActionsToCeCommand.ExecuteAsync(null);
        var first = ce.Records.Select(r => r.Description).ToList();
        Assert.True(first.Count > 20, $"only {first.Count} records arrived");
        Assert.Equal(first.Count, first.Distinct().Count());
        await vm.AddActionsToCeCommand.ExecuteAsync(null);

        Assert.Equal(first, ce.Records.Select(r => r.Description));
        Assert.Contains("already in the Cheat Engine table", vm.StatusText);
        Assert.DoesNotContain("Added", vm.StatusText);
    }

    [Fact]
    public async Task A_restarted_app_still_finds_the_records_it_added_before()
    {
        await using var ce = new FakeCe(canSkip: true);
        await Teleport(ce).AddActionsToCeCommand.ExecuteAsync(null);
        int before = ce.Records.Count;
        await Teleport(ce).AddActionsToCeCommand.ExecuteAsync(null);
        Assert.Equal(before, ce.Records.Count);
    }

    [Fact]
    public async Task A_record_the_user_deleted_comes_back_and_the_status_counts_both()
    {
        await using var ce = new FakeCe(canSkip: true);
        var vm = Teleport(ce);
        await vm.AddActionsToCeCommand.ExecuteAsync(null);
        int before = ce.Records.Count;
        ce.Delete("Teleport: Save marker 2");

        await vm.AddActionsToCeCommand.ExecuteAsync(null);

        Assert.Equal(before, ce.Records.Count);
        Assert.Contains("Added 1/", vm.StatusText);
        Assert.Contains("already", vm.StatusText);
    }

    /// <summary>The plugin compares the description and nothing else, so a record whose script holds a value from the
    /// panel must say that value in its name: otherwise the press after a change would keep the old value and report
    /// "already there".</summary>
    [Theory]
    [InlineData("cursor Z")]
    [InlineData("trace channel")]
    [InlineData("centre fallback")]
    [InlineData("distance")]
    [InlineData("horizontal")]
    [InlineData("X")]
    [InlineData("Y")]
    [InlineData("Z")]
    [InlineData("set rotation")]
    [InlineData("pitch")]
    [InlineData("yaw")]
    [InlineData("roll")]
    [InlineData("move speed")]
    [InlineData("gravity")]
    [InlineData("super jump")]
    [InlineData("gravity X")]
    [InlineData("gravity Y")]
    [InlineData("gravity Z")]
    [InlineData("world time")]
    [InlineData("player time")]
    public async Task A_changed_value_is_added_and_never_reported_as_already_there(string setting)
    {
        await using var ce = new FakeCe(canSkip: true);
        var vm = Teleport(ce);
        // The rotation values reach the script only as part of a rotation that is on.
        vm.CoordSetRotation = setting is "pitch" or "yaw" or "roll";
        await vm.AddActionsToCeCommand.ExecuteAsync(null);
        int before = ce.Records.Count;

        const double step = 0.0125;   // finer than two decimals, inside what the scripts carry
        switch (setting)
        {
            case "cursor Z": vm.ZOffset += step; break;
            case "trace channel": vm.TraceChannel += 1; break;
            case "centre fallback": vm.FallbackToCenter = !vm.FallbackToCenter; break;
            case "distance": vm.RelativeDistance += step; break;
            case "horizontal": vm.RelativeHorizontal = !vm.RelativeHorizontal; break;
            case "X": vm.CoordX += step; break;
            case "Y": vm.CoordY += step; break;
            case "Z": vm.CoordZ += step; break;
            case "set rotation": vm.CoordSetRotation = true; break;
            case "pitch": vm.CoordPitch += step; break;
            case "yaw": vm.CoordYaw += step; break;
            case "roll": vm.CoordRoll += step; break;
            case "move speed": vm.MoveSpeedExponent += step / 10; break;
            case "gravity": vm.GravityExponent += step / 10; break;
            case "super jump": vm.SuperJumpExponent += step / 10; break;
            case "gravity X": vm.GravDirX += step; break;
            case "gravity Y": vm.GravDirY += step; break;
            case "gravity Z": vm.GravDirZ += step; break;
            case "world time": vm.WorldTimeDilation += step / 10; break;
            case "player time": vm.PawnTimeDilation += step / 10; break;
            default: Assert.Fail(setting); break;
        }
        await vm.AddActionsToCeCommand.ExecuteAsync(null);

        Assert.Empty(ce.SkippedWithAnotherScript);
        Assert.Equal(before + 1, ce.Records.Count);
    }

    [Fact]
    public async Task A_plugin_from_before_the_skip_is_not_sent_it_and_works_as_it_did()
    {
        await using var ce = new FakeCe(canSkip: false);
        var vm = Teleport(ce);
        await vm.AddActionsToCeCommand.ExecuteAsync(null);
        int once = ce.Records.Count;
        await vm.AddActionsToCeCommand.ExecuteAsync(null);

        Assert.Equal(2 * once, ce.Records.Count);
        Assert.Equal(0, ce.RequestsWithIfExists);
        Assert.DoesNotContain("already", vm.StatusText);
    }

    // ---- single records whose script never changes ----

    [Theory]
    [InlineData("God Mode (toggle)")]
    [InlineData("Keep Foreground (toggle)")]
    [InlineData("See-through occluders (toggle)")]
    [InlineData("UE_GWorld")]
    [InlineData("UE_GameEngine")]
    public async Task A_fixed_record_pressed_twice_is_added_once_and_nothing_goes_to_the_clipboard(string which)
    {
        await using var ce = new FakeCe(canSkip: true);
        var platform = new Platform(_dir);
        for (int press = 0; press < 2; press++)
        {
            var vm = Teleport(ce, platform);   // a new one each time: the app was restarted in between
            await vm.CheckAobMakerAsync();
            await PressAsync(vm, which);
            Assert.Null(platform.Clipboard);
            Assert.Contains(press == 0 ? "Added" : "already in the Cheat Engine table", vm.StatusText);
        }
        Assert.Contains(which.StartsWith("UE_", StringComparison.Ordinal) ? "symbol " + which : which,
                        Assert.Single(ce.Records).Description);
    }

    [Fact]
    public async Task A_global_pointer_record_deleted_in_CE_is_added_again_by_the_same_session()
    {
        await using var ce = new FakeCe(canSkip: true);
        var platform = new Platform(_dir);
        var vm = Teleport(ce, platform);
        await PressAsync(vm, "UE_GWorld");
        ce.Delete(Assert.Single(ce.Records).Description);

        await PressAsync(vm, "UE_GWorld");

        Assert.Single(ce.Records);
        Assert.Null(platform.Clipboard);
    }

    [Fact]
    public async Task An_older_plugin_still_gets_a_global_pointer_once_a_session_then_the_clipboard()
    {
        await using var ce = new FakeCe(canSkip: false);
        var platform = new Platform(_dir);
        var vm = Teleport(ce, platform);
        await PressAsync(vm, "UE_GWorld");
        Assert.Null(platform.Clipboard);
        await PressAsync(vm, "UE_GWorld");
        Assert.Single(ce.Records);
        Assert.NotNull(platform.Clipboard);
    }

    [Fact]
    public async Task The_structure_dissect_record_is_added_once_and_its_file_is_replaced_each_time()
    {
        await using var ce = new FakeCe(canSkip: true);
        var vm = MainWindowInjectHelperTests.BuildVm(ce.Bridge());
        await vm.InjectDissectAutoCommand.ExecuteAsync(null);
        Assert.Contains("added to the current CE table", vm.StatusText);
        await vm.InjectDissectAutoCommand.ExecuteAsync(null);

        Assert.Single(ce.Records);
        Assert.Equal(2, ce.TableFilesWritten);
        Assert.Contains("already in the Cheat Engine table", vm.StatusText);
    }

    // ---- records whose content changes under one name: never skipped ----

    [Fact]
    public async Task The_coordinate_picker_is_added_again_with_the_new_entries()
    {
        await using var ce = new FakeCe(canSkip: true);
        var vm = Teleport(ce);
        vm.LoadCoordLibraryForGame("Game.exe");
        vm.CoordX = 1; vm.CoordY = 2; vm.CoordZ = 3;
        vm.AddCoordFromFieldsCommand.Execute(null);
        await vm.ExportCoordLuaCommand.ExecuteAsync(null);
        vm.CoordX = 4001;
        vm.AddCoordFromFieldsCommand.Execute(null);
        await vm.ExportCoordLuaCommand.ExecuteAsync(null);

        var pickers = ce.Records.Where(r => r.Description == CoordLibraryScriptGenerator.RecordDescription).ToList();
        Assert.Equal(2, pickers.Count);
        Assert.Contains("4001", pickers[1].Script);
        // The advisory row beside it is the same text every time, so that one is there once.
        Assert.Equal(1, ce.Records.Count(r => r.Description == CeInjectScriptGenerator.ReminderDescription));
    }

    // ---- fixtures ----

    private TeleportViewModel Teleport(FakeCe ce, Platform? platform = null)
        => new(new StubDumpService(), new MockLoggingService(), platform ?? new Platform(_dir), aobMaker: ce.Bridge(),
               experimentalGate: new FlyExportFollowsExperimentalTests.Gate(true));

    private static Task PressAsync(TeleportViewModel vm, string which) => which switch
    {
        "God Mode (toggle)" => vm.CopyGodModeScriptCommand.ExecuteAsync(null),
        "Keep Foreground (toggle)" => vm.CopyForegroundLockScriptCommand.ExecuteAsync(null),
        "See-through occluders (toggle)" => vm.AddSeeThroughToCeCommand.ExecuteAsync(null),
        "UE_GWorld" => vm.GetGWorldAddressCommand.ExecuteAsync(null),
        "UE_GameEngine" => vm.GetGameEngineAddressCommand.ExecuteAsync(null),
        _ => throw new ArgumentOutOfRangeException(nameof(which), which, null),
    };

    private sealed class Platform(string dir) : IPlatformService
    {
        public string? Clipboard { get; private set; }
        public bool TryAcquireSingleInstance() => true;
        public void ReleaseSingleInstance() { }
        public string GetAppDataPath() => dir;
        public string GetLogDirectoryPath() => Path.Combine(dir, "Logs");
        public Task<bool> CopyToClipboardAsync(string text) { Clipboard = text; return Task.FromResult(true); }
        public Task RevealInExplorerAsync(string path) => Task.CompletedTask;
        public string GetMachineName() => "TEST-MACHINE";
        public void CloseImeForWindow(IntPtr windowHandle) { }
        public Task<string?> ShowSaveFileDialogAsync(string defaultFileName, string filterName, string filterExtension)
            => Task.FromResult<string?>(null);
    }

    /// <summary>Cheat Engine with the AOBMaker plugin: an address list behind the plugin's pipe.</summary>
    private sealed class FakeCe : IAsyncDisposable
    {
        internal sealed record Record(string Group, string Description, string Script);

        private readonly string _pipe = $"UE5DumpSkipTest_{Guid.NewGuid():N}";
        private const int Instances = 3;
        private readonly bool _canSkip;
        private readonly CancellationTokenSource _stop = new();
        private readonly Task _serving;

        public List<Record> Records { get; } = new();
        /// <summary>Records left alone although the script sent was another one.</summary>
        public List<string> SkippedWithAnotherScript { get; } = new();
        public int RequestsWithIfExists { get; private set; }
        public int TableFilesWritten { get; private set; }

        public FakeCe(bool canSkip)
        {
            _canSkip = canSkip;
            // The plugin has one instance; three here only spare each request the wait for the last one's reconnect.
            _serving = Task.WhenAll(Enumerable.Range(0, Instances).Select(_ => Task.Run(ServeAsync)));
        }

        public AobMakerBridgeService Bridge() => new(new MockLoggingService(), _pipe, 5000, _ => true);

        public void Delete(string description) => Assert.Equal(1, Records.RemoveAll(r => r.Description == description));

        private JsonObject Answer(JsonElement q)
        {
            string type = q.GetProperty("type").GetString()!;
            string Text(string name) => q.TryGetProperty(name, out var v) ? v.GetString() ?? "" : "";
            switch (type)
            {
                case "GetCapabilities" when _canSkip:
                    return new JsonObject
                    {
                        ["type"] = "GetCapabilitiesResult", ["success"] = true, ["build"] = 201,
                        ["commands"] = new JsonArray("CreateAAScript"),
                        ["features"] = new JsonArray("CreateAAScript.id", "CreateAAScript.ifExists"),
                    };
                case "InjectTableFile":
                    TableFilesWritten++;
                    return new JsonObject { ["type"] = "InjectTableFileResult", ["success"] = true };
                case "CreateAAScript":
                    if (q.TryGetProperty("ifExists", out var mode))
                    {
                        RequestsWithIfExists++;
                        if (_canSkip)
                        {
                            Assert.Equal("skip", mode.GetString());
                            var there = Records.FirstOrDefault(r => r.Group == Text("group")
                                                                    && r.Description == Text("description"));
                            if (there != null)
                            {
                                if (there.Script != Text("script")) SkippedWithAnotherScript.Add(there.Description);
                                return new JsonObject
                                {
                                    ["type"] = "CreateAAScriptResult", ["success"] = true, ["skipped"] = true,
                                    ["existingIds"] = new JsonArray(12), ["id"] = 12,
                                    ["message"] = "A record with this description already exists there; nothing was created",
                                };
                            }
                        }
                    }
                    Records.Add(new Record(Text("group"), Text("description"), Text("script")));
                    return new JsonObject { ["type"] = "CreateAAScriptResult", ["success"] = true, ["id"] = Records.Count };
                default:
                    return new JsonObject { ["type"] = "Error", ["success"] = false, ["message"] = "Unknown type" };
            }
        }

        private async Task ServeAsync()
        {
            var ct = _stop.Token;
            using var server = new NamedPipeServerStream(_pipe, PipeDirection.InOut, Instances, PipeTransmissionMode.Byte,
                                                         PipeOptions.Asynchronous);
            while (!ct.IsCancellationRequested)
            {
                await server.WaitForConnectionAsync(ct);
                try
                {
                    var len = new byte[4];
                    await server.ReadExactlyAsync(len, ct);
                    var body = new byte[BitConverter.ToUInt32(len, 0)];
                    await server.ReadExactlyAsync(body, ct);
                    using var doc = JsonDocument.Parse(body);
                    var payload = Encoding.UTF8.GetBytes(Answer(doc.RootElement).ToJsonString());
                    await server.WriteAsync(BitConverter.GetBytes((uint)payload.Length), ct);
                    await server.WriteAsync(payload, ct);
                    await server.FlushAsync(ct);
                    server.WaitForPipeDrain();
                }
                catch (IOException) { /* the availability probe connects and leaves without asking */ }
                server.Disconnect();
            }
        }

        public async ValueTask DisposeAsync()
        {
            await _stop.CancelAsync();
            try { await _serving; } catch (OperationCanceledException) { }
            _stop.Dispose();
        }
    }
}
