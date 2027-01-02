using System;
using System.IO;
using System.Linq;
using System.Text.RegularExpressions;
using Microsoft.Data.Sqlite;
using UE5DumpUI.Core;
using UE5DumpUI.Models;
using UE5DumpUI.Services;
using UE5DumpUI.ViewModels;
using Xunit;

namespace UE5DumpUI.Tests;

public class SnapshotViewModelTests : IDisposable
{
    private readonly string _tempDir;
    private readonly SnapshotStore _store;

    public SnapshotViewModelTests()
    {
        _tempDir = Path.Combine(Path.GetTempPath(), $"UE5DumpSnapVm_{Guid.NewGuid():N}");
        Directory.CreateDirectory(_tempDir);
        _store = new SnapshotStore(new MockPlatformService(_tempDir));
    }

    public void Dispose()
    {
        try { if (Directory.Exists(_tempDir)) Directory.Delete(_tempDir, recursive: true); }
        catch { /* best effort */ }
    }

    // The logger handed to the most recently built VM. The store swallows a failed
    // capture (the outer catch deletes the partial row) and the VM only records the
    // reason in StatusText / ErrorMessage / the log, so a bare "collection was empty"
    // tells us nothing. Every store-shaped assertion in this class routes through
    // Diag() so a CI-only flake names its own cause on the first occurrence.
    private MockLoggingService _lastLog = new();

    // `got` is object? (not int) so the pre-store asserts — which report a bool?/string —
    // can route through the same diagnosis. Diag ONLY on the persisted-count assert is not
    // enough: a failure can surface earlier, at the first stub-recorded flag, and print
    // nothing.
    private string Diag(string what, object? got, SnapshotViewModel vm)
    {
        // ALL levels, not just WARN/ERROR: the INFO lines trace how far the capture got
        // (chunk counts, "Finalising…", the completion summary), which is what tells us
        // whether it died early or at the very end.
        var all = _lastLog.Messages;
        var tail = all.Count > 12 ? all.GetRange(all.Count - 12, 12) : all;
        return $"{what}, got {got?.ToString() ?? "null"}. status='{vm.StatusText}' error='{vm.ErrorMessage}' " +
               $"capturing={vm.IsCapturing} log[{all.Count}]:{Environment.NewLine}  " +
               string.Join(Environment.NewLine + "  ", tail);
    }

    // ---- [A4-PIVOT-CROSSGAME-ID] the Diff / Group picks do not follow an id into a different game ----

    private async Task SeedGameAsync(string pe, int count)
    {
        var ct = TestContext.Current.CancellationToken;
        _store.SetActiveGame(pe);
        for (int i = 0; i < count; i++)
        {
            long id = await _store.CreateSnapshotAsync(
                new SnapshotMeta { Label = $"{pe}{i}", PeHash = pe, GameSessionId = pe + "-S" }, ct);
            var o = new SnapshotCapturedObject
            {
                Index = 1, Addr = "0x1000", Name = "O_1", ClassName = "C", OuterClassName = "World", Path = "/G.M:L.O_1",
            };
            o.Fields.Add(new SnapshotCapturedField { Name = "HP", Type = "IntProperty", Hex = "64000000", Offset = 0x10 });
            await _store.WriteChunkAsync(id, new[] { o }, ct);
            await _store.FinalizeSnapshotAsync(id, 1, 1, ct);
        }
    }

    private static EngineState GameState(string pe) =>
        new() { PeHash = pe, UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "T" };

    [Fact]
    public async Task ADifferentGame_GetsItsOwnDefaultDiffPicks_NotTheOtherGamesIds()
    {
        await SeedGameAsync("A", 2);
        await SeedGameAsync("B", 3);
        var vm = new SnapshotViewModel(new StubDumpService(), _store, new MockLoggingService());
        vm.SetEngineState(GameState("A"));
        await vm.PendingRefresh!;
        Assert.Equal(2, vm.DiffB!.Id);   // A's two newest: A#1 -> A#2

        vm.SetEngineState(GameState("B"));
        await vm.PendingRefresh!;

        Assert.Equal(3, vm.DiffB!.Id);   // B's newest, not B#2 by A's id
        Assert.Equal(2, vm.DiffA!.Id);
    }

    // Stub that streams 3 objects (4 fields) across two non-empty chunks, then a
    // terminal empty chunk — mirrors the DLL's stateless cursor pagination.
    private sealed class CaptureStub : StubDumpService
    {
        public string? LastDataType;
        public bool? LastGameOnly;
        public bool? LastNativeC;
        public bool? LastAutoSkipNoise;
        public string? LastNumericFamily;
        public int ArraysCutPerChunk, ArraysCappedPerChunk;
        public bool WorkerFaults;

        public override Task<int> BeginSnapshotAsync(string dataType, CancellationToken ct = default)
        {
            LastDataType = dataType;
            return Task.FromResult(3);
        }

        public override Task<SnapshotChunkResult> SnapshotChunkAsync(
            string dataType, bool gameOnly, int offset, int limit,
            bool nativeC = false, bool autoSkipNoise = true,
            string numericFamily = "Any", CancellationToken ct = default)
        {
            LastGameOnly = gameOnly;
            LastNativeC = nativeC;
            LastAutoSkipNoise = autoSkipNoise;
            LastNumericFamily = numericFamily;
            var r = new SnapshotChunkResult
            {
                Total = 3, WalkMs = 5, SerializeMs = 2,
                ReadMs = 3, RxLogMs = 1, ParseMs = 7, BuildMs = 4, ArraysCut = ArraysCutPerChunk, ArraysCapped = ArraysCappedPerChunk, WorkerFaulted = WorkerFaults,
            };
            if (offset == 0)
            {
                r.Scanned = 2;
                r.Objects.Add(MakeObj(0, ("A", "IntProperty", "01000000"), ("B", "FloatProperty", "0000803F")));
                r.Objects.Add(MakeObj(1, ("A", "IntProperty", "02000000")));
            }
            else if (offset == 2)
            {
                r.Scanned = 1;
                r.Objects.Add(MakeObj(2, ("A", "IntProperty", "03000000")));
            }
            else
            {
                r.Scanned = 0;  // terminal
            }
            return Task.FromResult(r);
        }

        private static SnapshotCapturedObject MakeObj(int idx, params (string n, string t, string h)[] fields)
        {
            var o = new SnapshotCapturedObject
            {
                Index = idx, Addr = $"0x{idx:X}", Name = $"Obj_{idx}",
                ClassName = "BP_Thing_C", OuterClassName = "World",
                Path = $"/Game/Map.Map:PersistentLevel.Obj_{idx}",
            };
            foreach (var (n, t, h) in fields)
                o.Fields.Add(new SnapshotCapturedField { Name = n, Type = t, Hex = h });
            return o;
        }
    }

    // Delivers one chunk, then BLOCKS on the second fetch until cancelled — so a test can
    // cancel mid-stream deterministically and assert the partial snapshot is cleaned up.
    private sealed class BlockingCaptureStub : StubDumpService
    {
        public readonly TaskCompletionSource SecondChunkReached =
            new(TaskCreationOptions.RunContinuationsAsynchronously);

        public override Task<int> BeginSnapshotAsync(string dataType, CancellationToken ct = default)
            => Task.FromResult(100);

        public override async Task<SnapshotChunkResult> SnapshotChunkAsync(
            string dataType, bool gameOnly, int offset, int limit,
            bool nativeC = false, bool autoSkipNoise = true,
            string numericFamily = "Any", CancellationToken ct = default)
        {
            if (offset == 0)
            {
                var r = new SnapshotChunkResult { Total = 100, Scanned = 2 };
                var o = new SnapshotCapturedObject
                {
                    Index = 0, Addr = "0x0", Name = "Obj_0",
                    ClassName = "BP_Thing_C", OuterClassName = "World",
                    Path = "/Game/Map.Map:PersistentLevel.Obj_0",
                };
                o.Fields.Add(new SnapshotCapturedField { Name = "A", Type = "IntProperty", Hex = "01000000" });
                r.Objects.Add(o);
                return r;
            }
            SecondChunkReached.TrySetResult();
            await Task.Delay(System.Threading.Timeout.Infinite, ct);   // throws OCE on cancel
            return new SnapshotChunkResult { Total = 100, Scanned = 0 };
        }
    }

    // The rows the active game's DB holds, listed or not. A capture that never completed is still in progress, and the
    // list shows no capture in progress [SNAPSHOT-CRASH-PARTIAL], so an empty list cannot tell a deleted partial from
    // one left behind: only the tables can. Unpooled, so no handle outlives the read.
    private async Task<(long Snapshots, long Fields)> RawRowsAsync(CancellationToken ct)
    {
        await using var conn = new SqliteConnection(
            new SqliteConnectionStringBuilder { DataSource = _store.DatabasePath, Pooling = false }.ToString());
        await conn.OpenAsync(ct);
        async Task<long> CountAsync(string table)
        {
            await using var cmd = conn.CreateCommand();
            cmd.CommandText = $"SELECT COUNT(*) FROM {table};";
            return (long)(await cmd.ExecuteScalarAsync(ct) ?? 0L);
        }
        return (await CountAsync("snapshots"), await CountAsync("fields"));
    }

    [Fact]
    public async Task Capture_CancelMidStream_DeletesPartialSnapshot()
    {
        var ct = TestContext.Current.CancellationToken;
        var dump = new BlockingCaptureStub();
        var vm = new SnapshotViewModel(dump, _store, new MockLoggingService())
        {
            SelectedScope = "NumericNoByte", GameOnly = true, Label = "partial",
        };
        vm.SetEngineState(new EngineState { PeHash = "PEHASH", UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "01D9ABCDEF012345" });

        var task = vm.CaptureCommand.ExecuteAsync(null);
        await dump.SecondChunkReached.Task.WaitAsync(HangBound, ct);   // producer blocked on chunk 2
        Assert.Equal(1L, (await RawRowsAsync(ct)).Snapshots);   // precondition: the partial's row is there to delete
        vm.CancelCommand.Execute(null);
        await task;

        Assert.False(vm.IsCapturing);
        Assert.Contains("cancel", vm.StatusText, StringComparison.OrdinalIgnoreCase);
        Assert.Empty(await _store.ListSnapshotsAsync(ct));   // not finalised as a snapshot
        Assert.Equal((0L, 0L), await RawRowsAsync(ct));      // and deleted, row and fields
    }

    // Simulates a pipe DISCONNECT mid-capture: delivers one chunk, then the second
    // fetch throws a BARE OperationCanceledException (no token) WITHOUT the capture
    // token being cancelled — exactly how PipeClient surfaces a disconnect
    // (DisconnectAsync/Dispose complete pending requests via TrySetCanceled() with no
    // token). The producer must NOT treat this as a clean cancel.
    private sealed class DisconnectingCaptureStub : StubDumpService
    {
        public override Task<int> BeginSnapshotAsync(string dataType, CancellationToken ct = default)
            => Task.FromResult(100);

        public override Task<SnapshotChunkResult> SnapshotChunkAsync(
            string dataType, bool gameOnly, int offset, int limit,
            bool nativeC = false, bool autoSkipNoise = true,
            string numericFamily = "Any", CancellationToken ct = default)
        {
            if (offset == 0)
            {
                var r = new SnapshotChunkResult { Total = 100, Scanned = 2 };
                var o = new SnapshotCapturedObject
                {
                    Index = 0, Addr = "0x0", Name = "Obj_0",
                    ClassName = "BP_Thing_C", OuterClassName = "World",
                    Path = "/Game/Map.Map:PersistentLevel.Obj_0",
                };
                o.Fields.Add(new SnapshotCapturedField { Name = "A", Type = "IntProperty", Hex = "01000000" });
                r.Objects.Add(o);
                return Task.FromResult(r);
            }
            // Disconnect: a bare OCE while the capture token is NOT cancelled.
            throw new OperationCanceledException();
        }
    }

    // A pipe disconnect mid-capture must not be swallowed by the producer's catch: the
    // half-captured snapshot would be finalised is_usable=1 (the column default) and read
    // downstream as a complete dataset. The catch filters on lct.IsCancellationRequested,
    // so a bare disconnect-OCE faults the producer, CompleteSnapshotAsync is skipped, and
    // the partial is deleted — never left usable.
    [Fact]
    public async Task Capture_DisconnectMidStream_DoesNotSaveUsablePartial()
    {
        var ct = TestContext.Current.CancellationToken;
        var dump = new DisconnectingCaptureStub();
        var vm = new SnapshotViewModel(dump, _store, new MockLoggingService())
        {
            SelectedScope = "NumericNoByte", GameOnly = true, Label = "disc",
        };
        vm.SetEngineState(new EngineState { PeHash = "PEHASH", UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "01D9ABCDEF012345" });

        await vm.CaptureCommand.ExecuteAsync(null);

        Assert.False(vm.IsCapturing);
        // No snapshot may survive as usable — the truncated partial is deleted, not
        // finalised.
        Assert.Empty(await _store.ListSnapshotsAsync(ct));
        // The list hides a capture in progress, so the delete itself shows only in the tables.
        Assert.Equal((0L, 0L), await RawRowsAsync(ct));
    }

    // A disconnect BEFORE any snapshot row is created (bare OCE from BeginSnapshotAsync,
    // token uncancelled) — so there's no partial to delete/VACUUM and the auto-loop stops
    // deterministically without depending on SQLite reclaim timing (which is fast locally
    // but slow under CI lock contention — a mid-stream variant flakes on that timing).
    private sealed class DisconnectOnBeginStub : StubDumpService
    {
        public override Task<int> BeginSnapshotAsync(string dataType, CancellationToken ct = default)
            => Task.FromException<int>(new OperationCanceledException());
    }

    // A pipe disconnect during an AUTO-snapshot capture is reported as Failed (our token
    // isn't cancelled), so the loop stops cleanly via `case Failed`. Reported as
    // CaptureOutcome.Cancelled, the loop's `case Cancelled: return` would exit WITHOUT
    // StopAutoSnapshot() — leaving AutoSnapshotEnabled stuck true, _autoCts leaked, and
    // manual capture disabled (wedged).
    [Fact]
    public async Task AutoSnapshot_DisconnectMidCapture_StopsLoopWithoutWedge()
    {
        var ct = TestContext.Current.CancellationToken;
        var dump = new DisconnectOnBeginStub();
        var vm = new SnapshotViewModel(dump, _store, new MockLoggingService())
        {
            SelectedScope = "NumericNoByte", GameOnly = true,
        };
        vm.SetEngineState(new EngineState { PeHash = "PEHASH", UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "01D9ABCDEF012345" });

        // Start the periodic loop; its first capture hits the disconnect (bare OCE).
        vm.AutoSnapshotEnabled = true;
        var loop = vm.AutoLoopTaskForTests;
        Assert.NotNull(loop);
        await loop!.WaitAsync(TimeSpan.FromSeconds(30), ct);

        // The loop stopped itself (not wedged): toggle reset + manual capture re-enabled.
        Assert.False(vm.AutoSnapshotEnabled);
        Assert.True(vm.CanManualCapture);
        // No usable snapshot was left behind (none was even created): the list hides a capture in
        // progress, so "none created" is the tables' to say.
        Assert.Empty(await _store.ListSnapshotsAsync(ct));
        Assert.Equal((0L, 0L), await RawRowsAsync(ct));
    }

    // [AUTOSNAP-STOP-STALE-STATUS] Turning Auto OFF by hand cancels the loop mid-countdown; a
    // loop that left on OperationCanceledException without touching AutoStatusText would leave
    // the line frozen on "Auto: next snapshot in Ns" -- a capture that will never come.
    [Fact]
    public async Task AutoSnapshot_StoppedByHand_DoesNotKeepPromisingTheNextSnapshot()
    {
        var ct = TestContext.Current.CancellationToken;
        var vm = new SnapshotViewModel(new CaptureStub(), _store, new MockLoggingService())
        {
            SelectedScope = "NumericNoByte", GameOnly = true,
        };
        vm.SetEngineState(new EngineState { PeHash = "PEHASH", UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "01D9ABCDEF012345" });

        vm.AutoSnapshotEnabled = true;
        var loop = vm.AutoLoopTaskForTests;
        Assert.NotNull(loop);
        // The first capture runs at once; then the loop counts down to the next one.
        for (int i = 0; i < 300 && !vm.AutoStatusText.Contains("next snapshot", StringComparison.Ordinal); i++)
            await Task.Delay(50, ct);
        Assert.Contains("next snapshot", vm.AutoStatusText, StringComparison.Ordinal);

        vm.AutoSnapshotEnabled = false;                 // the user's toggle
        await loop!.WaitAsync(TimeSpan.FromSeconds(30), ct);

        Assert.DoesNotContain("next snapshot", vm.AutoStatusText, StringComparison.Ordinal);

        // The replacement text is en.axaml's (a NEW VM status string, [VM-INLINE-STRINGS]); Res
        // resolves to "" without an Application, so pin the resource itself.
        var axaml = File.ReadAllText(NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/Resources/Strings/en.axaml"));
        var stopped = System.Text.RegularExpressions.Regex.Match(axaml,
            @"x:Key=""str\.Snapshot\.Auto\.Stopped"">([^<]*)</sys:String>");
        Assert.True(stopped.Success, "str.Snapshot.Auto.Stopped missing from en.axaml");
        Assert.Contains("stopped", stopped.Groups[1].Value, StringComparison.Ordinal);
        Assert.Contains("{0}", stopped.Groups[1].Value, StringComparison.Ordinal);
    }

    // [AUTOSNAP-COUNTS-UNUSABLE] "Take N snapshots" means N the user can query; an unusable one is deleted before the
    // next capture.
    [Theory]
    [InlineData(false, "Auto done: captured 1")]
    [InlineData(true, "captured 0")]
    public async Task AutoSnapshot_FixedCount_CountsTheUsableOnes(bool faults, string expected)
    {
        var ct = TestContext.Current.CancellationToken;
        var vm = new SnapshotViewModel(new CaptureStub { WorkerFaults = faults }, _store, new MockLoggingService())
        {
            SelectedScope = "NumericNoByte", GameOnly = true,
            RetentionMode = AutoSnapshotRetentionMode.FixedCount, AutoSnapshotCount = 1,
        };
        vm.SetEngineState(new EngineState { PeHash = "PEHASH", UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "01D9ABCDEF012345" });

        vm.AutoSnapshotEnabled = true;
        var loop = vm.AutoLoopTaskForTests!;
        for (int i = 0; i < 300 && !loop.IsCompleted && !vm.AutoStatusText.Contains("next snapshot", StringComparison.Ordinal); i++)
            await Task.Delay(50, ct);
        var status = vm.AutoStatusText;
        vm.AutoSnapshotEnabled = false;
        await loop.WaitAsync(TimeSpan.FromSeconds(30), ct);

        Assert.Contains(expected, status, StringComparison.Ordinal);
        Assert.Equal(!faults, Assert.Single(await _store.ListSnapshotsAsync(ct)).IsUsable);
    }

    [Fact]
    public async Task Capture_StreamsAllChunks_PersistsWithCorrectCounts()
    {
        var dump = new CaptureStub();
        _lastLog = new MockLoggingService();
        var vm = new SnapshotViewModel(dump, _store, _lastLog)
        {
            SelectedScope = "NumericNoByte",
            GameOnly = true,
            Label = "run1",
        };
        vm.SetEngineState(new EngineState { PeHash = "PEHASH", UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "01D9ABCDEF012345" });

        Assert.True(vm.CanCapture);
        await vm.CaptureCommand.ExecuteAsync(null);

        Assert.False(vm.IsCapturing);
        Assert.Equal("NumericNoByte", dump.LastDataType);
        // These four are written by CaptureStub.SnapshotChunkAsync, so a NULL here means the
        // first chunk fetch never happened — the capture threw between BeginSnapshotAsync
        // (proven to have run by LastDataType above) and the producer's first fetch, i.e. in
        // CreateSnapshotAsync / BeginCaptureSessionAsync. That is the shape a CI-only flake
        // takes, so these carry Diag() too — not just the store assert below.
        Assert.True(dump.LastGameOnly, Diag("chunk fetch never ran (LastGameOnly)", dump.LastGameOnly, vm));
        Assert.False(dump.LastNativeC, Diag("Native-C default OFF (P3)", dump.LastNativeC, vm));
        Assert.True(dump.LastAutoSkipNoise, Diag("auto-skip noise default ON", dump.LastAutoSkipNoise, vm));

        var list = await _store.ListSnapshotsAsync(TestContext.Current.CancellationToken);
        // A capture that threw is swallowed: the outer catch deletes the partial row and
        // `finally` clears IsCapturing, so every assert above still passes and only the
        // count betrays it. Report the VM's own explanation instead of "was empty".
        Assert.True(list.Count == 1, Diag("expected 1 persisted snapshot", list.Count, vm));
        var saved = list[0];
        Assert.Equal("run1", saved.Label);
        Assert.Equal("PEHASH", saved.PeHash);
        // GameSessionId = PeHash-ProcessCreationTime; the per-launch
        // process creation time replaces ModuleBase, which is constant on no-ASLR games.
        Assert.Equal("PEHASH-01D9ABCDEF012345", saved.GameSessionId);
        Assert.Equal(504, saved.UeVersion);
        Assert.Equal(3, saved.ObjectCount);     // 3 objects streamed
        Assert.Equal(4, saved.FieldCount);      // 2 + 1 + 1 fields

        // The list refreshed into the VM, and the label reset for the next run.
        Assert.Single(vm.Snapshots);
        Assert.Equal("", vm.Label);
    }

    [Theory]
    [InlineData(0)]
    [InlineData(1)]
    public async Task Capture_SaysHowManyObjectsHadMoreElementsThanItReads(int perChunk)
    {
        // [FERN-REVIEW-REST-2026-12-23] Counted over the chunks (two here), and the snapshot is a usable one.
        _lastLog = new MockLoggingService();
        var vm = new SnapshotViewModel(new CaptureStub { ArraysCutPerChunk = perChunk }, _store, _lastLog)
        {
            SelectedScope = "NumericNoByte",
        };
        vm.SetEngineState(new EngineState { PeHash = "PEHASH", UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "01D9ABCDEF012345" });

        await vm.CaptureCommand.ExecuteAsync(null);

        var list = await _store.ListSnapshotsAsync(TestContext.Current.CancellationToken);
        Assert.True(list.Count == 1 && list[0].IsUsable, Diag("one usable snapshot", list.Count, vm));
        Assert.Equal(perChunk > 0, vm.StatusText.Contains("2 object(s) hold more array, map or set elements", StringComparison.Ordinal));
    }

    /// <summary>[UI-TEXT-3863-2027-01-02] And how many had one container longer than it keeps of each.</summary>
    [Theory]
    [InlineData(0)]
    [InlineData(1)]
    public async Task Capture_SaysHowManyObjectsHadALongerContainerThanItKeeps(int perChunk)
    {
        _lastLog = new MockLoggingService();
        var vm = new SnapshotViewModel(new CaptureStub { ArraysCappedPerChunk = perChunk }, _store, _lastLog)
        {
            SelectedScope = "NumericNoByte",
        };
        vm.SetEngineState(new EngineState { PeHash = "PEHASH", UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "01D9ABCDEF012345" });

        await vm.CaptureCommand.ExecuteAsync(null);

        var list = await _store.ListSnapshotsAsync(TestContext.Current.CancellationToken);
        Assert.True(list.Count == 1 && list[0].IsUsable, Diag("one usable snapshot", list.Count, vm));
        Assert.Equal(perChunk > 0, vm.StatusText.Contains(
            Res.Format("str.Snapshot.ArraysCapped", 2, Constants.SnapshotArrayCap), StringComparison.Ordinal));
        Assert.DoesNotContain("more array, map or set elements", vm.StatusText, StringComparison.Ordinal);
    }

    // [W1-SNAP-FAULT] The first chunk comes back with a DLL scan worker FAULT: part of its window
    // was never walked, although Scanned still covers all of it. Stored as is, the snapshot would
    // be finalised as complete and USABLE -- no warning badge, and auto-selected as a Diff /
    // Group / SPC / Pivot source.
    private sealed class FaultingCaptureStub : StubDumpService
    {
        public int ChunkCalls;

        public override Task<int> BeginSnapshotAsync(string dataType, CancellationToken ct = default)
            => Task.FromResult(6);

        public override Task<SnapshotChunkResult> SnapshotChunkAsync(
            string dataType, bool gameOnly, int offset, int limit,
            bool nativeC = false, bool autoSkipNoise = true,
            string numericFamily = "Any", CancellationToken ct = default)
        {
            ChunkCalls++;
            var r = new SnapshotChunkResult { Total = 6 };
            if (offset == 0)
            {
                r.Scanned = 3;
                r.WorkerFaulted = true;   // a worker threw inside [0, 3)
                var o = new SnapshotCapturedObject
                {
                    Index = 0, Addr = "0x0", Name = "Obj_0",
                    ClassName = "BP_Thing_C", OuterClassName = "World",
                    Path = "/Game/Map.Map:PersistentLevel.Obj_0",
                };
                o.Fields.Add(new SnapshotCapturedField { Name = "A", Type = "IntProperty", Hex = "01000000" });
                r.Objects.Add(o);
            }
            else if (offset == 3)
            {
                r.Scanned = 3;   // a clean chunk -- the capture must not reach it
            }
            return Task.FromResult(r);
        }
    }

    [Fact]
    public async Task Capture_WorkerFaultedChunk_IsFinalisedUnusable_AndSaysFault()
    {
        var dump = new FaultingCaptureStub();
        _lastLog = new MockLoggingService();
        var vm = new SnapshotViewModel(dump, _store, _lastLog)
        {
            SelectedScope = "NumericNoByte",
            GameOnly = true,
        };
        vm.SetEngineState(new EngineState { PeHash = "PEHASH", UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "01D9ABCDEF012345" });

        await vm.CaptureCommand.ExecuteAsync(null);

        var list = await _store.ListSnapshotsAsync(TestContext.Current.CancellationToken);
        Assert.True(list.Count == 1, Diag("the partial snapshot is kept, not deleted", list.Count, vm));
        Assert.False(list[0].IsUsable, Diag("a faulted chunk must NOT be finalised usable", list[0].IsUsable, vm));
        Assert.Equal(1, list[0].ObjectCount);   // what was captured is still stored

        // The status names the cause that happened -- a worker FAULT -- never a deadline.
        Assert.Contains("FAULT", vm.StatusText, StringComparison.Ordinal);
        Assert.DoesNotContain("deadline", vm.StatusText, StringComparison.OrdinalIgnoreCase);

        // Stops at the faulted chunk: a faulting decrypt stub is usually deterministic.
        Assert.Equal(1, dump.ChunkCalls);
    }

    // The control: the same stub shape with NO fault finalises usable, so the assert above is
    // not satisfied by a capture that marks everything unusable.
    [Fact]
    public async Task Capture_CleanChunks_StayUsable()
    {
        var dump = new CaptureStub();
        _lastLog = new MockLoggingService();
        var vm = new SnapshotViewModel(dump, _store, _lastLog) { SelectedScope = "NumericNoByte", GameOnly = true };
        vm.SetEngineState(new EngineState { PeHash = "PEHASH", UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "01D9ABCDEF012345" });

        await vm.CaptureCommand.ExecuteAsync(null);

        var list = await _store.ListSnapshotsAsync(TestContext.Current.CancellationToken);
        Assert.True(list.Count == 1, Diag("expected 1 persisted snapshot", list.Count, vm));
        Assert.True(list[0].IsUsable, Diag("a clean capture stays usable", list[0].IsUsable, vm));
        Assert.Equal("", list[0].PartialReason);   // [W1-PARTIAL-MARK] a complete capture is not marked partial
        Assert.DoesNotContain("FAULT", vm.StatusText, StringComparison.Ordinal);
    }

    [Fact]
    public async Task Capture_PassesIncludeNativeFields_ToSnapshotChunk()
    {
        var dump = new CaptureStub();
        var vm = new SnapshotViewModel(dump, _store, new MockLoggingService())
        {
            SelectedScope = "NumericNoByte",
            GameOnly = true,
            IncludeNativeFields = true,   // opt-in
            Label = "native-run",
        };
        vm.SetEngineState(new EngineState { PeHash = "PEHASH", UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "01D9ABCDEF012345" });

        await vm.CaptureCommand.ExecuteAsync(null);

        Assert.True(dump.LastNativeC);
    }

    [Fact]
    public async Task Capture_PassesAutoSkipNoise_ToSnapshotChunk()
    {
        var dump = new CaptureStub();
        var vm = new SnapshotViewModel(dump, _store, new MockLoggingService())
        {
            SelectedScope = "NumericNoByte",
            GameOnly = true,
            AutoSkipNoise = false,   // user opted OUT of the source-level skip
            Label = "no-skip-run",
        };
        vm.SetEngineState(new EngineState { PeHash = "PEHASH", UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "01D9ABCDEF012345" });

        await vm.CaptureCommand.ExecuteAsync(null);

        Assert.False(dump.LastAutoSkipNoise);
    }

    [Fact]
    public void CanCapture_RequiresEngineState()
    {
        var vm = new SnapshotViewModel(new CaptureStub(), _store, new MockLoggingService());
        Assert.False(vm.CanCapture);
        vm.SetEngineState(new EngineState { PeHash = "X" });
        Assert.True(vm.CanCapture);
    }

    // [UI-TEXT-3865-2027-01-02] The panel's "Connect to a game" line is about the connection, not about a busy tab.
    [Fact]
    public void Connect_line_shows_only_while_not_connected()
    {
        var vm = new SnapshotViewModel(new CaptureStub(), _store, new MockLoggingService());
        var raised = new List<string?>();
        vm.PropertyChanged += (_, e) => raised.Add(e.PropertyName);
        Assert.True(vm.IsNotConnected);

        vm.SetEngineState(new EngineState { PeHash = "X" });
        Assert.False(vm.IsNotConnected);
        Assert.Contains(nameof(vm.IsNotConnected), raised);
        vm.IsCapturing = true;
        Assert.False(vm.CanCapture);
        Assert.False(vm.IsNotConnected);   // busy, still connected
        vm.IsCapturing = false;

        raised.Clear();
        vm.ClearOnDisconnect();
        Assert.True(vm.IsNotConnected);
        Assert.False(vm.CanCapture);
        Assert.False(vm.CanManualCapture);
        Assert.False(vm.CanToggleAuto);
        foreach (var p in new[] { nameof(vm.IsNotConnected), nameof(vm.CanCapture), nameof(vm.CanManualCapture), nameof(vm.CanToggleAuto) })
            Assert.Contains(p, raised);
    }

    [Fact]
    public async Task Capture_DefaultFamily_SendsAny()
    {
        var dump = new CaptureStub();
        var vm = new SnapshotViewModel(dump, _store, new MockLoggingService()) { Label = "fam-default" };
        vm.SetEngineState(new EngineState { PeHash = "PEHASH", UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "01D9ABCDEF012345" });

        await vm.CaptureCommand.ExecuteAsync(null);

        Assert.Equal("Any", dump.LastNumericFamily);   // "All numeric" -> wire "Any"
    }

    [Theory]
    [InlineData("Floats only", "FloatsOnly")]
    [InlineData("Integers only", "IntegersOnly")]
    public async Task Capture_PassesNumericFamily_ToSnapshotChunk(string label, string wire)
    {
        var dump = new CaptureStub();
        var vm = new SnapshotViewModel(dump, _store, new MockLoggingService())
        {
            SelectedFamily = label,
            Label = "fam-run",
        };
        vm.SetEngineState(new EngineState { PeHash = "PEHASH", UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "01D9ABCDEF012345" });

        await vm.CaptureCommand.ExecuteAsync(null);

        Assert.Equal(wire, dump.LastNumericFamily);
    }

    [Fact]
    public async Task Capture_MaxDatasetCap_StopsEarly_AndKeepsPartial()
    {
        var dump = new ManyChunkStub();
        // Decorate the real store so the capture session reports a footprint OVER the
        // 512 MB cap on the very first poll — the cap should stop the producer early.
        var store = new CapDecoratorStore(_store, fakeBytes: 600L * 1024 * 1024);
        var vm = new SnapshotViewModel(dump, store, new MockLoggingService())
        {
            SelectedMaxDataset = "512 MB",
            Label = "capped",
        };
        vm.SetEngineState(new EngineState { PeHash = "PEHASH", UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "01D9ABCDEF012345" });

        await vm.CaptureCommand.ExecuteAsync(null);

        Assert.False(vm.IsCapturing);
        // Stopped well before the stub's 10-chunk natural end (the cap fired).
        Assert.True(dump.FetchCount < 10, $"expected early stop, fetched {dump.FetchCount} chunks");
        Assert.Contains("cap", vm.StatusText, StringComparison.OrdinalIgnoreCase);
        // CRITICAL: the partial snapshot is KEPT + finalised (NOT deleted like a cancel).
        var list = await _store.ListSnapshotsAsync(TestContext.Current.CancellationToken);
        var saved = Assert.Single(list);
        Assert.True(saved.ObjectCount > 0, "partial snapshot should hold the captured objects");
    }

    // [SNAPCAP-WHOLE-DB-2026-12-29] The cap is one capture's: what the database already holds is not the capture's size, or every
    // capture into a database past the cap keeps its first chunk alone.
    [Fact]
    public async Task Capture_MaxDatasetCap_DoesNotCountWhatTheDatabaseHeldBefore()
    {
        var dump = new ManyChunkStub();
        var store = new CapDecoratorStore(_store, fakeBytes: 10L * 1024 * 1024, heldBefore: 600L * 1024 * 1024);
        var vm = new SnapshotViewModel(dump, store, new MockLoggingService()) { SelectedMaxDataset = "512 MB", Label = "second" };
        vm.SetEngineState(new EngineState { PeHash = "PEHASH", UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "01D9ABCDEF012345" });

        await vm.CaptureCommand.ExecuteAsync(null);

        var saved = Assert.Single(await _store.ListSnapshotsAsync(TestContext.Current.CancellationToken));
        Assert.Equal("", saved.PartialReason);
        Assert.DoesNotContain("cap", vm.StatusText.Replace("Captured", ""), StringComparison.OrdinalIgnoreCase);
    }

    // ---- [W1-PARTIAL-MARK] a kept partial carries a PERSISTED marker, not only a status line ----

    [Fact]
    public async Task Capture_MaxDatasetCap_PersistsTheCapMarker_AndStaysUsable()
    {
        var dump = new ManyChunkStub();
        var store = new CapDecoratorStore(_store, fakeBytes: 600L * 1024 * 1024);
        var vm = new SnapshotViewModel(dump, store, new MockLoggingService())
        {
            SelectedMaxDataset = "512 MB",
            Label = "capped",
        };
        vm.SetEngineState(new EngineState { PeHash = "PEHASH", UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "01D9ABCDEF012345" });

        await vm.CaptureCommand.ExecuteAsync(null);

        var saved = Assert.Single(await _store.ListSnapshotsAsync(TestContext.Current.CancellationToken));
        Assert.Equal(Constants.SnapshotPartialCap, saved.PartialReason);
        // Still usable: is_usable=0 would auto-delete the partial the cap deliberately keeps.
        Assert.True(saved.IsUsable);
    }

    [Fact]
    public async Task Capture_LowDiskMidCapture_PersistsTheDiskLowMarker_NotTheCapOne()
    {
        // Plenty of room at the pre-flight guard; the drive "fills" on the first chunk fetch, so the
        // mid-capture poll -- not the pre-check -- is what stops it. Its stop ALSO sets capReached, so
        // this is the test that tells the two reasons apart.
        var platform = new DiskStubPlatformService(_tempDir)
        {
            FreeBytes  = 500L * 1024 * 1024 * 1024,
            TotalBytes = 1024L * 1024 * 1024 * 1024,
        };
        var dump = new ManyChunkStub { OnFetch = () => platform.FreeBytes = 1L * 1024 * 1024 * 1024 };
        var vm = new SnapshotViewModel(dump, _store, new MockLoggingService(), gate: null, platform: platform)
        {
            SelectedScope = "NumericNoByte", Label = "lowdisk",
        };
        vm.SetEngineState(new EngineState { PeHash = "PEHASH", UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "01D9ABCDEF012345" });

        await vm.CaptureCommand.ExecuteAsync(null);

        Assert.True(dump.FetchCount < 10, $"expected the low-disk stop, fetched {dump.FetchCount} chunks");
        var saved = Assert.Single(await _store.ListSnapshotsAsync(TestContext.Current.CancellationToken));
        Assert.Equal(Constants.SnapshotPartialDiskLow, saved.PartialReason);
        Assert.True(saved.IsUsable);
    }

    // [R7-D-06] The consumer polls the size after EVERY write, including the chunks already fetched when the producer
    // reached the end. A DB already past the Max Dataset (e.g. from earlier snapshots under an Unlimited quota) trips
    // that poll on the one and only chunk of a small capture -- which is complete, and must not be stored as "cap".
    [Fact]
    public async Task Capture_ThatFetchedEveryChunk_IsNotMarkedPartial_EvenWhenTheSizePollFires()
    {
        var dump = new OneChunkStub();
        var store = new CapDecoratorStore(_store, fakeBytes: 600L * 1024 * 1024);
        var vm = new SnapshotViewModel(dump, store, new MockLoggingService())
        {
            SelectedMaxDataset = "512 MB",
            Label = "whole",
        };
        vm.SetEngineState(new EngineState { PeHash = "PEHASH", UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "01D9ABCDEF012345" });

        await vm.CaptureCommand.ExecuteAsync(null);

        var saved = Assert.Single(await _store.ListSnapshotsAsync(TestContext.Current.CancellationToken));
        Assert.Equal(2, saved.ObjectCount);            // every object was captured
        Assert.Equal("", saved.PartialReason);         // ...so it is not a partial
        Assert.DoesNotContain("partial", vm.StatusText, StringComparison.OrdinalIgnoreCase);
    }

    // [R7-S8] The same poll can find the DRIVE low after that last write: nothing was cut short, so the snapshot is not
    // a partial -- but the user must still hear it, because the next capture will be refused.
    [Fact]
    public async Task Capture_ThatFetchedEveryChunk_StillWarnsWhenTheDriveRanLow()
    {
        var platform = new DiskStubPlatformService(_tempDir)
        {
            FreeBytes  = 500L * 1024 * 1024 * 1024,
            TotalBytes = 1024L * 1024 * 1024 * 1024,
        };
        var dump = new OneChunkStub { OnFetch = () => platform.FreeBytes = 1L * 1024 * 1024 * 1024 };
        var vm = new SnapshotViewModel(dump, _store, new MockLoggingService(), gate: null, platform: platform)
        {
            SelectedScope = "NumericNoByte", Label = "lastchunk",
        };
        vm.SetEngineState(new EngineState { PeHash = "PEHASH", UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "01D9ABCDEF012345" });

        await vm.CaptureCommand.ExecuteAsync(null);

        var saved = Assert.Single(await _store.ListSnapshotsAsync(TestContext.Current.CancellationToken));
        Assert.Equal(2, saved.ObjectCount);
        Assert.Equal("", saved.PartialReason);                                        // complete, not a partial
        Assert.Contains("low disk", vm.StatusText, StringComparison.OrdinalIgnoreCase);  // ...but the drive is low
        Assert.DoesNotContain("partial", vm.StatusText, StringComparison.OrdinalIgnoreCase);
    }

    // One chunk that holds the whole (2-object) world: the producer's natural end on the first fetch.
    private sealed class OneChunkStub : StubDumpService
    {
        /// <summary>Runs on every chunk fetch -- lets a test change the world mid-capture.</summary>
        public Action? OnFetch;

        public override Task<int> BeginSnapshotAsync(string dataType, CancellationToken ct = default)
            => Task.FromResult(2);

        public override Task<SnapshotChunkResult> SnapshotChunkAsync(
            string dataType, bool gameOnly, int offset, int limit,
            bool nativeC = false, bool autoSkipNoise = true,
            string numericFamily = "Any", CancellationToken ct = default)
        {
            OnFetch?.Invoke();
            var r = new SnapshotChunkResult { Total = 2, Scanned = offset < 2 ? 2 : 0 };
            for (int i = offset; i < 2; i++)
            {
                var o = new SnapshotCapturedObject
                {
                    Index = i, Addr = $"0x{i + 1:X}", Name = $"Obj_{i}",
                    ClassName = "BP_Thing_C", OuterClassName = "World",
                    Path = $"/Game/Map.Map:PersistentLevel.Obj_{i}",
                };
                o.Fields.Add(new SnapshotCapturedField { Name = "A", Type = "IntProperty", Hex = "01000000" });
                r.Objects.Add(o);
            }
            return Task.FromResult(r);
        }
    }

    // Streams 1 object per chunk over a 20-object total (10 chunks of scanned=2) so a
    // working max-dataset cap stops it EARLY; a broken cap still terminates at chunk 10.
    private sealed class ManyChunkStub : StubDumpService
    {
        public int FetchCount;
        /// <summary>Runs on every chunk fetch -- lets a test change the world mid-capture.</summary>
        public Action? OnFetch;

        public override Task<int> BeginSnapshotAsync(string dataType, CancellationToken ct = default)
            => Task.FromResult(20);

        public override Task<SnapshotChunkResult> SnapshotChunkAsync(
            string dataType, bool gameOnly, int offset, int limit,
            bool nativeC = false, bool autoSkipNoise = true,
            string numericFamily = "Any", CancellationToken ct = default)
        {
            FetchCount++;
            OnFetch?.Invoke();
            var r = new SnapshotChunkResult { Total = 20, Scanned = 2 };
            if (offset < 20)
            {
                var o = new SnapshotCapturedObject
                {
                    Index = offset, Addr = $"0x{offset:X}", Name = $"Obj_{offset}",
                    ClassName = "BP_Thing_C", OuterClassName = "World",
                    Path = $"/Game/Map.Map:PersistentLevel.Obj_{offset}",
                };
                o.Fields.Add(new SnapshotCapturedField { Name = "A", Type = "IntProperty", Hex = "01000000" });
                r.Objects.Add(o);
            }
            else r.Scanned = 0;   // terminal (only reached if the cap never fires)
            return Task.FromResult(r);
        }
    }

    // Wraps a real ISnapshotStore but hands out capture sessions whose CurrentSizeBytes
    // is what the database held before, and from the first write on that plus a fixed value, so a test can drive the
    // max-dataset cap deterministically without writing hundreds of MB. All other calls pass through to the inner store.
    private sealed class CapDecoratorStore : ISnapshotStore
    {
        private readonly ISnapshotStore _inner;
        private readonly long _fakeBytes, _heldBefore;
        public CapDecoratorStore(ISnapshotStore inner, long fakeBytes, long heldBefore = 0) { _inner = inner; _fakeBytes = fakeBytes; _heldBefore = heldBefore; }

        public async Task<ICaptureSession> BeginCaptureSessionAsync(CancellationToken ct = default)
            => new CapSession(await _inner.BeginCaptureSessionAsync(ct), _fakeBytes, _heldBefore);

        public string DatabasePath => _inner.DatabasePath;
        public void SetActiveGame(string? p) => _inner.SetActiveGame(p);
        public Task<long> CreateSnapshotAsync(SnapshotMeta m, CancellationToken ct = default) => _inner.CreateSnapshotAsync(m, ct);
        public Task<int> WriteChunkAsync(long s, IReadOnlyList<SnapshotCapturedObject> o, CancellationToken ct = default) => _inner.WriteChunkAsync(s, o, ct);
        public Task FinalizeSnapshotAsync(long s, int oc, int fc, CancellationToken ct = default) => _inner.FinalizeSnapshotAsync(s, oc, fc, ct);
        public Task<IReadOnlyList<SnapshotMeta>> ListSnapshotsAsync(CancellationToken ct = default) => _inner.ListSnapshotsAsync(ct);
        public Task DeleteSnapshotAsync(long s, bool reclaim = false, CancellationToken ct = default) => _inner.DeleteSnapshotAsync(s, reclaim, ct);
        public Task DeleteAllSnapshotsAsync(CancellationToken ct = default) => _inner.DeleteAllSnapshotsAsync(ct);
        public Task<SnapshotUsage> GetUsageAsync(CancellationToken ct = default) => _inner.GetUsageAsync(ct);
        public Task<SnapshotDiffResult> DiffSnapshotsAsync(long a, long b, SnapshotDiffFilter f, CancellationToken ct = default) => _inner.DiffSnapshotsAsync(a, b, f, ct);
        public Task<SnapshotGroupResult> GroupMatchAsync(SnapshotGroupQuery q, CancellationToken ct = default) => _inner.GroupMatchAsync(q, ct);
        public Task<SpcResult> SpcQueryAsync(SpcQuery q, CancellationToken ct = default) => _inner.SpcQueryAsync(q, ct);
        public Task<SpcGroupResult> SpcGroupQueryAsync(SpcGroupQuery q, CancellationToken ct = default) => _inner.SpcGroupQueryAsync(q, ct);
        public Task<DiscoveryResult> DiscoverChangesAsync(DiscoveryQuery q, CancellationToken ct = default) => _inner.DiscoverChangesAsync(q, ct);
        public Task<IReadOnlyList<PivotClassInfo>> ListPivotClassesAsync(long s, CancellationToken ct = default) => _inner.ListPivotClassesAsync(s, ct);
        public Task<IReadOnlyList<PivotFieldInfo>> ListPivotFieldsAsync(long s, string c, CancellationToken ct = default) => _inner.ListPivotFieldsAsync(s, c, ct);
        public Task<PivotResult> PivotAsync(PivotQuery q, CancellationToken ct = default) => _inner.PivotAsync(q, ct);
        public Task<IReadOnlyList<PivotClassInfo>> ListPivotArrayClassesAsync(long s, CancellationToken ct = default) => _inner.ListPivotArrayClassesAsync(s, ct);
        public Task<IReadOnlyList<PivotArrayFieldInfo>> ListPivotArrayFieldsAsync(long s, string c, CancellationToken ct = default) => _inner.ListPivotArrayFieldsAsync(s, c, ct);
        public Task<IReadOnlyList<PivotFieldInfo>> ListPivotArrayPropsAsync(long s, string c, string af, CancellationToken ct = default) => _inner.ListPivotArrayPropsAsync(s, c, af, ct);
        public Task<PivotResult> PivotArrayAsync(ArrayPivotQuery q, CancellationToken ct = default) => _inner.PivotArrayAsync(q, ct);
        public Task<int> EnforceQuotaAsync(long b, CancellationToken ct = default) => _inner.EnforceQuotaAsync(b, ct);
        public HashSet<string> GetClassDenylist(DenylistScope scope) => _inner.GetClassDenylist(scope);
        public void SetClassDenylist(DenylistScope scope, HashSet<string> classes) => _inner.SetClassDenylist(scope, classes);
    }

    private sealed class CapSession : ICaptureSession
    {
        private readonly ICaptureSession _inner;
        private readonly long _fakeBytes;
        private long _size;
        public CapSession(ICaptureSession inner, long fakeBytes, long heldBefore) { _inner = inner; _fakeBytes = heldBefore + fakeBytes; _size = heldBefore; }
        public long CurrentSizeBytes() => _size;
        public int WriteChunk(long s, IReadOnlyList<SnapshotCapturedObject> o, CancellationToken ct = default) { _size = _fakeBytes; return _inner.WriteChunk(s, o, ct); }
        public Task CompleteSnapshotAsync(long s, int oc, int fc, bool isUsable = true, string partialReason = "", CancellationToken ct = default) => _inner.CompleteSnapshotAsync(s, oc, fc, isUsable, partialReason, ct);
        public ValueTask DisposeAsync() => _inner.DisposeAsync();
    }

    private static SnapshotCapturedObject Obj(int idx, string field, string type, string hex)
    {
        var o = new SnapshotCapturedObject
        {
            Index = idx, Addr = $"0x{idx:X}", Name = $"O_{idx}",
            ClassName = "C", OuterClassName = "W", Path = $"/Game/M.M:L.O_{idx}",
        };
        o.Fields.Add(new SnapshotCapturedField { Name = field, Type = type, Hex = hex });
        return o;
    }

    [Fact]
    public async Task RunDiff_PopulatesChangedRows_AndDefaultsPickers()
    {
        var ct = TestContext.Current.CancellationToken;
        _store.SetActiveGame("G");
        long a = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = "a" }, ct);
        await _store.WriteChunkAsync(a, new[] { Obj(1, "HP", "IntProperty", "64000000") }, ct);  // 100
        await _store.FinalizeSnapshotAsync(a, 1, 1, ct);
        long b = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = "b" }, ct);
        await _store.WriteChunkAsync(b, new[] { Obj(1, "HP", "IntProperty", "5A000000") }, ct);  // 90
        await _store.FinalizeSnapshotAsync(b, 1, 1, ct);

        // Store already scoped to "G" above; a single awaited refresh avoids the
        // SetEngineState fire-and-forget refresh racing this one.
        var vm = new SnapshotViewModel(new CaptureStub(), _store, new MockLoggingService());
        await vm.RefreshCommand.ExecuteAsync(null);

        // Default pickers: A = older, B = newer.
        Assert.Equal(a, vm.DiffA!.Id);
        Assert.Equal(b, vm.DiffB!.Id);
        Assert.True(vm.CanRunDiff);

        await vm.RunDiffCommand.ExecuteAsync(null);
        var row = Assert.Single(vm.DiffRows);
        Assert.Equal("HP", row.PropName);
        Assert.Equal("100", row.OldValue);
        Assert.Equal("90", row.NewValue);
        Assert.Equal(SnapshotDiffDirection.Down, row.Direction);
    }

    [Fact]
    public async Task GroupMode_TwoSnapshots_DefaultsCompareToSecond()
    {
        var ct = TestContext.Current.CancellationToken;
        _store.SetActiveGame("GG2");
        long a = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = "a" }, ct);
        await _store.WriteChunkAsync(a, new[] { Obj(1, "HP", "IntProperty", "64000000") }, ct);
        await _store.FinalizeSnapshotAsync(a, 1, 1, ct);
        long b = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = "b" }, ct);
        await _store.WriteChunkAsync(b, new[] { Obj(1, "HP", "IntProperty", "5A000000") }, ct);
        await _store.FinalizeSnapshotAsync(b, 1, 1, ct);

        var vm = new SnapshotViewModel(new CaptureStub(), _store, new MockLoggingService());
        await vm.RefreshCommand.ExecuteAsync(null);
        Assert.Null(vm.GroupCompareSnapshot);   // empty until Group mode

        vm.IsGroupMode = true;

        Assert.Equal(b, vm.GroupSnapshot!.Id);          // primary = newest
        Assert.Equal(a, vm.GroupCompareSnapshot!.Id);   // compare pre-filled with the OTHER one
        Assert.True(vm.IsGroupCompareMode);             // → Mode B ready in one switch
    }

    [Fact]
    public async Task GroupMode_ThreeSnapshots_LeavesCompareEmpty()
    {
        var ct = TestContext.Current.CancellationToken;
        _store.SetActiveGame("GG3");
        foreach (var lbl in new[] { "a", "b", "c" })
        {
            long id = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = lbl }, ct);
            await _store.WriteChunkAsync(id, new[] { Obj(1, "HP", "IntProperty", "64000000") }, ct);
            await _store.FinalizeSnapshotAsync(id, 1, 1, ct);
        }

        var vm = new SnapshotViewModel(new CaptureStub(), _store, new MockLoggingService());
        await vm.RefreshCommand.ExecuteAsync(null);

        vm.IsGroupMode = true;

        Assert.NotNull(vm.GroupSnapshot);        // primary still defaults to newest
        Assert.Null(vm.GroupCompareSnapshot);    // 3+ → ambiguous, left for the user
    }

    [Fact]
    public async Task Diff_ClientFilter_NarrowsRowsLive()
    {
        var ct = TestContext.Current.CancellationToken;
        _store.SetActiveGame("G2");
        long a = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = "a" }, ct);
        await _store.WriteChunkAsync(a, new[]
        {
            Obj(1, "HP", "IntProperty", "64000000"),    // 100
            Obj(2, "Mana", "IntProperty", "0A000000"),  // 10
        }, ct);
        await _store.FinalizeSnapshotAsync(a, 2, 2, ct);
        long b = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = "b" }, ct);
        await _store.WriteChunkAsync(b, new[]
        {
            Obj(1, "HP", "IntProperty", "5A000000"),    // 90  (down)
            Obj(2, "Mana", "IntProperty", "14000000"),  // 20  (up)
        }, ct);
        await _store.FinalizeSnapshotAsync(b, 2, 2, ct);

        var vm = new SnapshotViewModel(new CaptureStub(), _store, new MockLoggingService());
        await vm.RefreshCommand.ExecuteAsync(null);
        await vm.RunDiffCommand.ExecuteAsync(null);
        Assert.Equal(2, vm.DiffRows.Count);

        // Typing a field filter narrows the grid live (no re-query).
        vm.DiffPropFilter = "HP";
        Assert.Equal("HP", Assert.Single(vm.DiffRows).PropName);

        vm.DiffPropFilter = "";   // cleared -> restored
        Assert.Equal(2, vm.DiffRows.Count);

        // Direction filter is also client-side.
        vm.SelectedDiffDirection = "Increased";
        Assert.Equal("Mana", Assert.Single(vm.DiffRows).PropName);
    }

    [Fact]
    public async Task Diff_GlobalFilter_ValueRange_AndPickerOptions()
    {
        var ct = TestContext.Current.CancellationToken;
        _store.SetActiveGame("G4");
        long a = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = "a" }, ct);
        await _store.WriteChunkAsync(a, new[]
        {
            Obj(1, "HP", "IntProperty", "64000000"),    // 100
            Obj(2, "Mana", "IntProperty", "0A000000"),  // 10
        }, ct);
        await _store.FinalizeSnapshotAsync(a, 2, 2, ct);
        long b = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = "b" }, ct);
        await _store.WriteChunkAsync(b, new[]
        {
            Obj(1, "HP", "IntProperty", "5A000000"),    // 90  (down)
            Obj(2, "Mana", "IntProperty", "14000000"),  // 20  (up)
        }, ct);
        await _store.FinalizeSnapshotAsync(b, 2, 2, ct);

        var vm = new SnapshotViewModel(new CaptureStub(), _store, new MockLoggingService());
        await vm.RefreshCommand.ExecuteAsync(null);
        await vm.RunDiffCommand.ExecuteAsync(null);
        Assert.Equal(2, vm.DiffRows.Count);

        // Picker candidates are the distinct field/class values from the result set.
        Assert.Contains("HP", vm.DiffFieldOptions);
        Assert.Contains("Mana", vm.DiffFieldOptions);
        Assert.Contains("C", vm.DiffClassOptions);

        // Global filter matches across columns: "90" appears only on the HP row's New.
        vm.DiffGlobalFilter = "90";
        Assert.Equal("HP", Assert.Single(vm.DiffRows).PropName);
        vm.DiffGlobalFilter = "";
        Assert.Equal(2, vm.DiffRows.Count);

        // New-value range is button-applied; New<=50 keeps only Mana (20), drops HP (90).
        vm.DiffNewMax = "50";
        Assert.Equal(2, vm.DiffRows.Count);   // not applied until the button
        vm.ApplyDiffRangeCommand.Execute(null);
        Assert.Equal("Mana", Assert.Single(vm.DiffRows).PropName);

        vm.ResetDiffRangeCommand.Execute(null);
        Assert.Equal(2, vm.DiffRows.Count);
        Assert.Equal("", vm.DiffNewMax);
    }

    /// <summary>[KEYWORD-BOX-VIEW-KEEP] A filter edit that shows the same diff rows must not
    /// re-set the grid (up to 50,000 rows): that throws it to its first row and drops the
    /// selection.</summary>
    [Fact]
    public async Task Diff_filter_edit_showing_the_same_rows_keeps_the_list_and_the_selection()
    {
        var ct = TestContext.Current.CancellationToken;
        _store.SetActiveGame("G4");
        long a = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = "a" }, ct);
        await _store.WriteChunkAsync(a, new[]
        {
            Obj(1, "HP", "IntProperty", "64000000"),
            Obj(2, "Mana", "IntProperty", "0A000000"),
        }, ct);
        await _store.FinalizeSnapshotAsync(a, 2, 2, ct);
        long b = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = "b" }, ct);
        await _store.WriteChunkAsync(b, new[]
        {
            Obj(1, "HP", "IntProperty", "5A000000"),
            Obj(2, "Mana", "IntProperty", "14000000"),
        }, ct);
        await _store.FinalizeSnapshotAsync(b, 2, 2, ct);
        var vm = new SnapshotViewModel(new CaptureStub(), _store, new MockLoggingService());
        await vm.RefreshCommand.ExecuteAsync(null);
        await vm.RunDiffCommand.ExecuteAsync(null);
        Assert.Equal(2, vm.DiffRows.Count);
        vm.SelectedDiffRow = vm.DiffRows[1];
        var picked = vm.SelectedDiffRow;
        int changes = 0;
        vm.DiffRows.CollectionChanged += (_, _) => changes++;

        vm.DiffGlobalFilter = " ";                // no term: the same rows

        Assert.Equal(0, changes);
        Assert.Same(picked, vm.SelectedDiffRow);

        // A real narrowing hands the View the pick; clearing a COLUMN box while the global
        // one stays is a clear too.
        var modes = new List<UE5DumpUI.Helpers.FilterViewRestore>();
        vm.DiffView.CaptureView = () => new UE5DumpUI.Helpers.FilterViewState(new object[] { picked! }, null);
        vm.DiffView.RestoreView = (_, mode) => modes.Add(mode);
        vm.DiffPropFilter = "HP";
        vm.DiffPropFilter = "";
        Assert.Equal(new[] { UE5DumpUI.Helpers.FilterViewRestore.Narrowed,
                             UE5DumpUI.Helpers.FilterViewRestore.Cleared }, modes);
    }

    [Fact]
    public async Task OpenInLiveWalker_RaisesNavigateWithObjectAddress()
    {
        var ct = TestContext.Current.CancellationToken;
        _store.SetActiveGame("G3");
        var vm = new SnapshotViewModel(new CaptureStub(), _store, new MockLoggingService());

        string? navAddr = null;
        vm.NavigateToInstance += a => navAddr = a;

        var row = new SnapshotDiffRow { ObjAddr = "0x7FF600001234", ClassName = "C", PropName = "HP" };
        vm.OpenInLiveWalkerCommand.Execute(row);
        Assert.Equal("0x7FF600001234", navAddr);

        // Null / empty address is a no-op.
        navAddr = null;
        vm.OpenInLiveWalkerCommand.Execute(new SnapshotDiffRow { ObjAddr = "" });
        Assert.Null(navAddr);
    }

    // ---- Snapshot Group Match (UI) ----

    private static SnapshotCapturedObject GMakeObj(int idx, string cls,
        params (string n, string t, int off, string h)[] fields)
    {
        var o = new SnapshotCapturedObject
        {
            Index = idx, Addr = $"0x{idx * 0x1000:X}", Name = $"{cls}_{idx}",
            ClassName = cls, OuterClassName = "World", Path = $"/Game/Map:{cls}_{idx}",
        };
        foreach (var (n, t, off, h) in fields)
            o.Fields.Add(new SnapshotCapturedField { Name = n, Type = t, Offset = off, Hex = h });
        return o;
    }

    private async Task<SnapshotViewModel> NewVmWithSnapshotAsync(CancellationToken ct)
    {
        _store.SetActiveGame("GVM");
        long id = await _store.CreateSnapshotAsync(
            new SnapshotMeta { Label = "s", Scope = "NumericNoByte", PeHash = "GVM", GameSessionId = "GVM-T" }, ct);
        await _store.WriteChunkAsync(id, new[]
        {
            GMakeObj(1, "BP_Player_C",
                ("Str", "IntProperty", 0x20, "18000000"),   // 24
                ("Def", "IntProperty", 0x24, "0A000000"),   // 10
                ("Dex", "IntProperty", 0x28, "0E000000")),  // 14
            GMakeObj(2, "BP_Player_C",
                ("Str", "IntProperty", 0x20, "18000000"),   // 24
                ("Def", "IntProperty", 0x24, "63000000")),  // 99 (no 10 -> won't match)
        }, ct);
        await _store.FinalizeSnapshotAsync(id, 2, 5, ct);

        _lastLog = new MockLoggingService();
        var vm = new SnapshotViewModel(new CaptureStub(), _store, _lastLog);
        vm.SetEngineState(new EngineState { PeHash = "GVM", UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "T" });
        // Drain the refresh SetEngineState itself started. Running RefreshCommand here
        // instead would not replace that refresh but race it — two concurrent
        // UiCollection.Reset passes over one ObservableCollection (see DrainAsync).
        await DrainAsync(vm.PendingRefresh, "SetEngineState refresh");
        return vm;
    }

    /// <summary>How long a wait on the VM's own work may take before the test calls it a hang. It turns a hang into
    /// a failure and measures nothing else: the VM queues its store reads on the thread pool, and under the loaded
    /// full parallel suite a queued read can wait many seconds for a thread, so a tight bound fails work that is only
    /// slow. [SNAPSHOT-GROUPMATCH-FLAKE] 2026-11-19</summary>
    private static readonly TimeSpan HangBound = TimeSpan.FromSeconds(60);

    /// <summary>Await the refresh the VM ITSELF started, bounded by <see cref="HangBound"/>.
    /// SetEngineState's refresh is fire-and-forget, so a test that followed it with an awaited RefreshCommand would
    /// run BOTH over the same Snapshots collection: duplicated rows, or a torn null slot that surfaces as an NRE
    /// inside OnIsGroupModeChanged, naming nothing. The failure says how long it waited and the refresh's state, so a
    /// slow refresh and a hung one read differently.</summary>
    private static async Task DrainAsync(Task? pending, string what)
    {
        Assert.True(pending is not null, $"{what}: the VM never started it (seam unassigned)");
        var waited = System.Diagnostics.Stopwatch.StartNew();
        var finished = await Task.WhenAny(
            pending!, Task.Delay(HangBound, TestContext.Current.CancellationToken));
        Assert.True(ReferenceEquals(finished, pending),
            $"{what} did not finish within {HangBound.TotalSeconds:0}s (waited {waited.Elapsed.TotalSeconds:0.0}s; " +
            $"the refresh is {pending!.Status})");
        await pending!;   // observe any fault it captured
    }

    // ---- [W1-GROUP-DENYLIST] group mode applies the Diff denylist -- and says so ----

    private async Task<SnapshotViewModel> GroupVmAsync(bool withDenylist, CancellationToken ct)
    {
        _store.SetActiveGame("GVM");
        _store.SetClassDenylist(DenylistScope.Diff, withDenylist
            ? new HashSet<string>(StringComparer.Ordinal) { "Noise_C" }
            : new HashSet<string>(StringComparer.Ordinal));
        var vm = await NewVmWithSnapshotAsync(ct);
        vm.IsGroupMode = true;
        vm.GroupInputs[0].ScanType = ValueScanType.Exact; vm.GroupInputs[0].Value = "24";
        vm.GroupInputs[1].ScanType = ValueScanType.Exact; vm.GroupInputs[1].Value = "10";
        return vm;
    }

    [Fact]
    public async Task GroupMatch_WithADenylist_SaysClassesAreHidden_AndWhereToSeeThem()
    {
        var vm = await GroupVmAsync(withDenylist: true, TestContext.Current.CancellationToken);

        await vm.RunGroupMatchCommand.ExecuteAsync(null);

        Assert.Contains("1 class(es) hidden by the Diff denylist", vm.GroupStatusText);
        Assert.Contains("Diff mode", vm.GroupStatusText);
    }

    [Fact]
    public async Task GroupMatch_WithoutADenylist_SaysNothingAboutIt()
    {
        var vm = await GroupVmAsync(withDenylist: false, TestContext.Current.CancellationToken);

        await vm.RunGroupMatchCommand.ExecuteAsync(null);

        Assert.DoesNotContain("denylist", vm.GroupStatusText);
    }

    [Fact]
    public async Task GroupMatch_PopulatesCandidates_FromSeededSnapshot()
    {
        var ct = TestContext.Current.CancellationToken;
        var vm = await NewVmWithSnapshotAsync(ct);

        vm.IsGroupMode = true;
        Assert.NotNull(vm.GroupSnapshot);                  // defaulted to the newest snapshot
        vm.GroupInputs[0].ScanType = ValueScanType.Exact; vm.GroupInputs[0].Value = "24";
        vm.GroupInputs[1].ScanType = ValueScanType.Exact; vm.GroupInputs[1].Value = "10";
        Assert.True(vm.CanRunGroupMatch);

        await vm.RunGroupMatchCommand.ExecuteAsync(null);

        // Surface the VM's own explanation on failure. Under the full parallel suite a
        // flake of this assert with a bare "collection was empty" says nothing:
        // GroupStatusText already distinguishes a store error from a cancellation from a
        // genuine zero-row match, so fail with it attached.
        Assert.True(vm.GroupCandidates.Count == 1,
            Diag("expected 1 candidate", vm.GroupCandidates.Count, vm) +
            $" groupStatus='{vm.GroupStatusText}' snapshot={vm.GroupSnapshot?.Id.ToString() ?? "null"}");
        var c = vm.GroupCandidates[0];
        Assert.Equal(1, c.InstanceIndex);                  // only object 1 holds 24 AND 10
        Assert.All(c.Slots, s => Assert.True(s.Locked));
    }

    /// <summary>
    /// The snapshot corpus caps each slot's witness list, and it must SAY SO — with the same
    /// sentence the live Group Scan uses, naming the cap that actually applied.
    ///
    /// <para><b>Why this is worth four arms.</b> "The notice appeared" is satisfied by a flag
    /// hardwired true; "no notice appeared" is satisfied by one hardwired false. Only the PAIR
    /// discriminates, and only if both arms return a real candidate so the difference between
    /// them is the sentence and nothing else. Arm C then ties the sentence to the truth: the
    /// number it prints must equal the number of leaves actually kept. That is the hazard
    /// <c>[SOLIDEHELD-2026-08-21]</c> and <c>[CADENCEGAP-2026-08-22]</c> name — the report and the
    /// reality computed by different code paths.</para>
    ///
    /// <para>Arm D: raising Value Search's per-slot cap must not move
    /// the snapshot's. It is asserted structurally rather than by driving two view-models,
    /// because the guarantee IS structural — <c>SnapshotStore</c> calls
    /// <c>GroupMatch.Run</c> without a cap argument, so the default
    /// <c>Constants.GroupPerSlotCap</c> is the only value that can ever apply. Pass a fifth
    /// argument at either call site and this fails.</para>
    ///
    /// <para>⚠ What it does NOT cover: that the sentence is legible on screen. It is a VM
    /// string here. <c>SnapshotPanel.axaml</c> renders it in a <c>WrapPanel</c>, and without
    /// <c>TextWrapping</c> or a <c>ToolTip</c> there the notice about truncation would itself
    /// be truncated.</para>
    /// </summary>
    [Theory]
    [InlineData(0, false)]   // exactly at the cap  -> no notice   (the control)
    [InlineData(1, true)]    // one over the cap    -> notice
    public async Task GroupMatch_SaysWhenASlotWasTruncated(int overCap, bool expectNotice)
    {
        var ct = TestContext.Current.CancellationToken;
        int cap = Constants.GroupPerSlotCap;          // derived, never hardcoded
        int n = cap + overCap;

        _store.SetActiveGame("GCAP");
        long id = await _store.CreateSnapshotAsync(
            new SnapshotMeta { Label = "cap", Scope = "NumericNoByte", PeHash = "GCAP", GameSessionId = "GCAP-T" }, ct);

        // One object, n IntProperty fields, every one holding 7. Both slots then match every
        // field, so each slot's witness list is n long and the cap decides what survives.
        var fields = new (string, string, int, string)[n];
        for (int i = 0; i < n; i++) fields[i] = ($"F{i}", "IntProperty", 0x20 + 4 * i, "07000000");
        await _store.WriteChunkAsync(id, new[] { GMakeObj(1, "BP_Capped_C", fields) }, ct);
        await _store.FinalizeSnapshotAsync(id, 1, n, ct);

        _lastLog = new MockLoggingService();
        var vm = new SnapshotViewModel(new CaptureStub(), _store, _lastLog);
        vm.SetEngineState(new EngineState { PeHash = "GCAP", UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "T" });
        await DrainAsync(vm.PendingRefresh, "SetEngineState refresh");

        vm.IsGroupMode = true;
        Assert.NotNull(vm.GroupSnapshot);
        vm.GroupInputs[0].ScanType = ValueScanType.Exact; vm.GroupInputs[0].Value = "7";
        vm.GroupInputs[1].ScanType = ValueScanType.Exact; vm.GroupInputs[1].Value = "7";
        await vm.RunGroupMatchCommand.ExecuteAsync(null);

        // BOTH arms must produce a candidate. Without this the "no notice" arm could be
        // satisfied by matching nothing at all, which is not the state being tested.
        Assert.True(vm.GroupCandidates.Count == 1,
            $"n={n} cap={cap}: expected 1 candidate, got {vm.GroupCandidates.Count}. " +
            $"status='{vm.GroupStatusText}'");

        var sentence = PartialResultNotice.PerSlotWitnessCap(cap);
        if (expectNotice)
        {
            Assert.Contains(sentence, vm.GroupStatusText, StringComparison.Ordinal);
            // Arm C — the sentence must not be able to lie. It names `cap`; the slot must
            // really have kept exactly that many leaves.
            // ⚠ MatchedOffsets, NOT MatchCount. MatchCount is the DLL's own count and the
            // snapshot builder leaves it at 0 (ValueScanModels.cs `GroupSlotMatch` and `GroupCandidate`) — asserting
            // it would have read 0 in BOTH arms and compared nothing at all.
            var slot = vm.GroupCandidates[0].Slots[0];
            Assert.Equal(cap, slot.MatchedOffsets.Count);
        }
        else
        {
            Assert.DoesNotContain(sentence, vm.GroupStatusText, StringComparison.Ordinal);
            // and it really did keep everything, so "no notice" is the truth and not silence
            Assert.Equal(n, vm.GroupCandidates[0].Slots[0].MatchedOffsets.Count);
        }
    }

    /// <summary>
    /// The snapshot cap is fixed and does NOT follow Value Search's
    /// setting. Structural, because the guarantee is structural — nothing can reach the store
    /// to change it.
    /// </summary>
    [Fact]
    public void SnapshotGroupMatch_NeverTakesAPerSlotCapFromTheCaller()
    {
        var src = File.ReadAllText(FindRepoFile(Path.Combine("ui", "UE5DumpUI", "Services", "SnapshotStore.cs")));
        var calls = Regex.Matches(src, @"GroupMatch\.Run\(([^;]*?)\)\s*\)");

        // Guard the guard: if the pattern stops matching, the assertion below is vacuous.
        Assert.True(calls.Count >= 2,
            $"found {calls.Count} GroupMatch.Run call site(s) in SnapshotStore.cs — expected the " +
            "known 2 (Mode A and Mode B). The scan has probably stopped matching.");

        foreach (Match c in calls)
        {
            // 4 arguments: leaves, slots, out perSlot, out capHit. A 5th is a cap.
            int commas = c.Groups[1].Value.Count(ch => ch == ',');
            Assert.True(commas == 3,
                "SnapshotStore passes a per-slot cap to GroupMatch.Run: " +
                c.Value.Replace("\r", " ").Replace("\n", " ") +
                " — the snapshot corpus's cap must stay Constants.GroupPerSlotCap so it cannot " +
                "drift from what result.PerSlotCap reports, and so Value Search's setting cannot " +
                "silently move it.");
        }
    }

    private static string FindRepoFile(string relative)
    {
        var dir = new DirectoryInfo(AppContext.BaseDirectory);
        for (int i = 0; i < 8 && dir != null; i++, dir = dir.Parent)
        {
            var candidate = Path.Combine(dir.FullName, relative);
            if (File.Exists(candidate)) return candidate;
        }
        throw new FileNotFoundException("could not locate " + relative + " from " + AppContext.BaseDirectory);
    }

    [Fact]
    public async Task GroupRows_AddRemove_BoundedTwoToFour()
    {
        var ct = TestContext.Current.CancellationToken;
        var vm = await NewVmWithSnapshotAsync(ct);

        Assert.Equal(2, vm.GroupInputs.Count);
        Assert.False(vm.CanRemoveGroupRow);                // at the min
        vm.AddGroupRowCommand.Execute(null);
        vm.AddGroupRowCommand.Execute(null);
        Assert.Equal(4, vm.GroupInputs.Count);
        Assert.False(vm.CanAddGroupRow);                   // at the max
        vm.AddGroupRowCommand.Execute(null);               // no-op past 4
        Assert.Equal(4, vm.GroupInputs.Count);
        vm.RemoveGroupRowCommand.Execute(null);
        Assert.Equal(3, vm.GroupInputs.Count);
    }

    [Fact]
    public async Task GroupMatch_MissingValue_ShowsErrorNoCandidates()
    {
        var ct = TestContext.Current.CancellationToken;
        var vm = await NewVmWithSnapshotAsync(ct);

        vm.GroupInputs[0].Value = "24";                    // slot 2 left blank -> store validation error
        await vm.RunGroupMatchCommand.ExecuteAsync(null);

        Assert.Empty(vm.GroupCandidates);
        Assert.False(string.IsNullOrEmpty(vm.GroupStatusText));
    }

    private async Task<SnapshotViewModel> NewVmWith2SnapshotsAsync(CancellationToken ct)
    {
        var vm = await NewVmWithSnapshotAsync(ct);
        long id2 = await _store.CreateSnapshotAsync(
            new SnapshotMeta { Label = "s2", Scope = "NumericNoByte", PeHash = "GVM", GameSessionId = "GVM-T" }, ct);
        await _store.WriteChunkAsync(id2, new[] { GMakeObj(9, "BP_Player_C", ("Str", "IntProperty", 0x20, "18000000")) }, ct);
        await _store.FinalizeSnapshotAsync(id2, 1, 1, ct);
        await vm.RefreshCommand.ExecuteAsync(null);
        return vm;
    }

    [Fact]
    public async Task GroupCompareSnapshot_PreservedAcrossRefresh()
    {
        var ct = TestContext.Current.CancellationToken;
        var vm = await NewVmWith2SnapshotsAsync(ct);
        Assert.True(vm.Snapshots.Count >= 2);

        vm.GroupSnapshot = vm.Snapshots[0];
        vm.GroupCompareSnapshot = vm.Snapshots[1];   // Mode B
        Assert.True(vm.IsGroupCompareMode);
        long compareId = vm.GroupCompareSnapshot!.Id;

        await vm.RefreshCommand.ExecuteAsync(null);  // e.g. after a capture completes

        Assert.NotNull(vm.GroupCompareSnapshot);     // preserved (dropped, it would revert to Mode A)
        Assert.Equal(compareId, vm.GroupCompareSnapshot!.Id);
        Assert.True(vm.IsGroupCompareMode);
    }

    [Fact]
    public async Task GroupRowActions_DisabledForCrossSessionSnapshot()
    {
        var ct = TestContext.Current.CancellationToken;
        _store.SetActiveGame("GVM");
        long id = await _store.CreateSnapshotAsync(
            new SnapshotMeta { Label = "old-session", Scope = "NumericNoByte", PeHash = "GVM", GameSessionId = "GVM-OLD" }, ct);
        await _store.WriteChunkAsync(id, new[] { GMakeObj(1, "BP_Player_C", ("Str", "IntProperty", 0x20, "18000000")) }, ct);
        await _store.FinalizeSnapshotAsync(id, 1, 1, ct);

        var vm = new SnapshotViewModel(new CaptureStub(), _store, new MockLoggingService());
        // Current live session is GVM-NEW; the snapshot is from GVM-OLD (a previous run).
        vm.SetEngineState(new EngineState { PeHash = "GVM", UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "NEW" });
        await DrainAsync(vm.PendingRefresh, "SetEngineState refresh");
        vm.GroupSnapshot = vm.Snapshots[0];

        // Cross-session: every per-slot handoff (Live / Copy / Locate-GWorld / Locate-GameEngine)
        // must be disabled — its captured obj_addr is stale in the running game.
        Assert.False(vm.CanUseGroupRowActions);
        Assert.False(vm.CanLocateGroupRowInGWorld);
    }

    [Fact]
    public async Task IsGroupCompareMode_RaisedWhenPrimaryChanges()
    {
        var ct = TestContext.Current.CancellationToken;
        var vm = await NewVmWith2SnapshotsAsync(ct);
        vm.GroupSnapshot = vm.Snapshots[0];
        vm.GroupCompareSnapshot = vm.Snapshots[1];
        Assert.True(vm.IsGroupCompareMode);

        bool raised = false;
        vm.PropertyChanged += (_, e) => { if (e.PropertyName == nameof(vm.IsGroupCompareMode)) raised = true; };
        vm.GroupSnapshot = vm.Snapshots[1];          // primary now equals compare -> collapses to Mode A

        Assert.True(raised);                          // OnGroupSnapshotChanged re-raises it
        Assert.False(vm.IsGroupCompareMode);
    }

    [Fact]
    public async Task Capture_BlockedWhenDiskBelowGuard()
    {
        var ct = TestContext.Current.CancellationToken;
        var dump = new CaptureStub();
        // 1 GB free on a 1 TB drive → the 10% / 50 GB guard needs 50 GB → refuse.
        var platform = new DiskStubPlatformService(_tempDir)
        {
            FreeBytes  = 1L * 1024 * 1024 * 1024,
            TotalBytes = 1024L * 1024 * 1024 * 1024,
        };
        var vm = new SnapshotViewModel(dump, _store, new MockLoggingService(), gate: null, platform: platform)
        {
            SelectedScope = "NumericNoByte",
        };
        vm.SetEngineState(new EngineState { PeHash = "PEHASH", UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "01D9ABCDEF012345" });

        await vm.CaptureCommand.ExecuteAsync(null);

        Assert.False(vm.IsCapturing);
        Assert.Empty(await _store.ListSnapshotsAsync(ct));   // guard refused before any write
        Assert.Equal((0L, 0L), await RawRowsAsync(ct));      // not even a row in progress, which no list shows
        Assert.Null(dump.LastDataType);                      // BeginSnapshot never reached
        Assert.Contains("disk", vm.StatusText, StringComparison.OrdinalIgnoreCase);
    }

    // [SNAPSHOT-CRASH-PARTIAL] A capture a crashed run left is listed nowhere, so no Delete reaches it, and the cleanup
    // at a capture's start is what removes it. A capture the free-disk guard refuses never gets that far, and a drive
    // that stays low would keep the dead capture's rows -- possibly the very space it is short of -- for good.
    [Fact]
    public async Task Capture_RefusedForLowDisk_StillRemovesACaptureACrashedRunLeft()
    {
        var ct = TestContext.Current.CancellationToken;
        static SnapshotCapturedObject Obj(int i)
        {
            var o = new SnapshotCapturedObject
            {
                Index = i, Addr = $"0x{i:X}", Name = $"O_{i}", ClassName = "C", OuterClassName = "World", Path = $"/G.M:L.O_{i}",
            };
            o.Fields.Add(new SnapshotCapturedField { Name = "HP", Type = "IntProperty", Hex = "64000000", Offset = 0x10 });
            return o;
        }
        var died = new SnapshotStore(new MockPlatformService(_tempDir), log: null, captureOwner: "a run that crashed");
        died.SetActiveGame("PEHASH");
        long dead = await died.CreateSnapshotAsync(new SnapshotMeta { Label = "cut short", Scope = "NumericNoByte" }, ct);
        await died.WriteChunkAsync(dead, new[] { Obj(1) }, ct);
        _store.SetActiveGame("PEHASH");
        long whole = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = "whole", Scope = "NumericNoByte" }, ct);
        await _store.WriteChunkAsync(whole, new[] { Obj(2) }, ct);
        await _store.FinalizeSnapshotAsync(whole, 1, 1, ct);
        // A drift-flagged snapshot is listed, so the user sees and can delete it: it waits for a capture that starts,
        // and a refused one is not that -- nor may a refusal run that cleanup's VACUUM on a low drive.
        long flagged = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = "drifted", Scope = "NumericNoByte" }, ct);
        await using (var s = await _store.BeginCaptureSessionAsync(ct))
        {
            int n = s.WriteChunk(flagged, new[] { Obj(3) }, ct);
            await s.CompleteSnapshotAsync(flagged, 1, n, isUsable: false, ct: ct);
        }

        var dump = new CaptureStub();
        // 1 GB free on a 1 TB drive: the 10% / 50 GB guard refuses.
        var platform = new DiskStubPlatformService(_tempDir)
        {
            FreeBytes  = 1L * 1024 * 1024 * 1024,
            TotalBytes = 1024L * 1024 * 1024 * 1024,
        };
        var vm = new SnapshotViewModel(dump, _store, new MockLoggingService(), gate: null, platform: platform)
        {
            SelectedScope = "NumericNoByte",
        };
        vm.SetEngineState(new EngineState { PeHash = "PEHASH", UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "01D9ABCDEF012345" });
        await vm.PendingRefresh!;
        Assert.Equal((3L, 3L), await RawRowsAsync(ct));   // precondition: the dead capture, the whole and the flagged

        await vm.CaptureCommand.ExecuteAsync(null);

        Assert.Null(dump.LastDataType);                   // still refused: BeginSnapshot never reached
        Assert.Contains("disk", vm.StatusText, StringComparison.OrdinalIgnoreCase);
        Assert.Equal((2L, 2L), await RawRowsAsync(ct));   // the dead capture's row and field are gone, no more
        Assert.Equal(new[] { flagged, whole }, (await _store.ListSnapshotsAsync(ct)).Select(m => m.Id));
    }

    [Fact]
    public async Task Capture_AllowedWhenDiskAboveGuard()
    {
        var ct = TestContext.Current.CancellationToken;
        var dump = new CaptureStub();
        // Plenty of free space → the guard passes and the capture proceeds normally.
        var platform = new DiskStubPlatformService(_tempDir)
        {
            FreeBytes  = 500L * 1024 * 1024 * 1024,
            TotalBytes = 1024L * 1024 * 1024 * 1024,
        };
        var vm = new SnapshotViewModel(dump, _store, new MockLoggingService(), gate: null, platform: platform)
        {
            SelectedScope = "NumericNoByte", Label = "ok",
        };
        vm.SetEngineState(new EngineState { PeHash = "PEHASH", UEVersion = 504, ModuleBase = "7FF600000000", ProcessCreationTime = "01D9ABCDEF012345" });

        await vm.CaptureCommand.ExecuteAsync(null);

        Assert.Equal("NumericNoByte", dump.LastDataType);    // BeginSnapshot reached
        Assert.Single(await _store.ListSnapshotsAsync(ct));  // snapshot persisted
    }

    // ---- a quota that is not a preset keeps its own value (the latent hazard [W1-QUOTA-UNLIMITED] records) ----
    //
    // A hand-edited experimental.json can hold any MB. The label map sent everything that is not a preset to "1 GB", and
    // the label is what the combo and the auto-quota raise write back -- so a 3000 MB quota could come back as 1024.

    [Fact]
    public void ANonPresetQuota_IsShownAsItself_AndWritesItselfBack()
    {
        var gate = new ExperimentalGate(new MockPlatformService(_tempDir)) { SnapshotQuotaMb = 3000 };
        var vm = new SnapshotViewModel(new StubDumpService(), _store, new MockLoggingService(), gate);

        Assert.NotEqual("1 GB", vm.SelectedQuotaLabel);
        Assert.Contains(vm.SelectedQuotaLabel, vm.QuotaOptions);    // the combo can show the label it holds
        Assert.Equal(3000, gate.SnapshotQuotaMb);

        var own = vm.SelectedQuotaLabel;
        vm.SelectedQuotaLabel = "2 GB";
        vm.SelectedQuotaLabel = own;                                // picked again from the combo
        Assert.Equal(3000, gate.SnapshotQuotaMb);
    }

    // The auto-quota raise picks from AutoSnapshotPlanner.QuotaPresetBytes and shows its pick through the combo's labels.
    // A preset the labels do not name, or name as another size, is a lowered quota: every label must write its preset back.
    [Fact]
    public void TheQuotaCombosPresets_AreTheAutoQuotaPlannersPresets()
    {
        var gate = new ExperimentalGate(new MockPlatformService(_tempDir)) { SnapshotQuotaMb = 1024 };
        var vm = new SnapshotViewModel(new StubDumpService(), _store, new MockLoggingService(), gate);

        var presetBytes = new List<long>();
        foreach (var label in vm.QuotaOptions.Where(l => l != "Unlimited"))
        {
            vm.SelectedQuotaLabel = label;
            presetBytes.Add(gate.SnapshotQuotaMb * 1024L * 1024);
        }
        Assert.Equal(AutoSnapshotPlanner.QuotaPresetBytes, presetBytes);

        vm.SelectedQuotaLabel = "Unlimited";
        Assert.Equal(0, gate.SnapshotQuotaMb);
    }

    // Platform double whose free/total disk space is configurable, for the free-disk-space
    // guard tests. Only the disk methods matter here; the rest are minimal no-ops.
    private sealed class DiskStubPlatformService : IPlatformService
    {
        private readonly string _appData;
        public long FreeBytes { get; set; } = long.MaxValue;
        public long TotalBytes { get; set; }
        public DiskStubPlatformService(string appData) => _appData = appData;

        public long GetFreeDiskSpaceBytes(string path) => FreeBytes;
        public long GetTotalDiskSpaceBytes(string path) => TotalBytes;

        public bool TryAcquireSingleInstance() => true;
        public void ReleaseSingleInstance() { }
        public string GetAppDataPath() => _appData;
        public string GetLogDirectoryPath() => Path.Combine(_appData, "Logs");
        public Task<bool> CopyToClipboardAsync(string text) => Task.FromResult(true);
        public Task RevealInExplorerAsync(string path) => Task.CompletedTask;
        public string GetMachineName() => "TEST-MACHINE";
        public void CloseImeForWindow(IntPtr windowHandle) { }
        public Task<string?> ShowSaveFileDialogAsync(string defaultFileName, string filterName, string filterExtension)
            => Task.FromResult<string?>(null);
    }

    // ---- [SNAPCAP-OTHER-GAMES-DB-2026-12-30] a capture belongs to the game it started on ----

    /// <summary>Delivers one chunk, then holds the second fetch until the test releases it as the pipe client surfaces a
    /// disconnect: a bare cancel, no token.</summary>
    private sealed class HeldDisconnectStub : StubDumpService
    {
        public readonly TaskCompletionSource Reached = new(TaskCreationOptions.RunContinuationsAsynchronously);
        public readonly TaskCompletionSource Release = new(TaskCreationOptions.RunContinuationsAsynchronously);
        /// <summary>The second fetch ends the capture normally instead of dropping it.</summary>
        public bool Finish;

        public override Task<int> BeginSnapshotAsync(string dataType, CancellationToken ct = default) => Task.FromResult(4);

        public override async Task<SnapshotChunkResult> SnapshotChunkAsync(
            string dataType, bool gameOnly, int offset, int limit,
            bool nativeC = false, bool autoSkipNoise = true,
            string numericFamily = "Any", CancellationToken ct = default)
        {
            var r = new SnapshotChunkResult { Total = 4, Scanned = offset < 4 ? 2 : 0 };
            if (offset >= 2)
            {
                Reached.TrySetResult();
                await Release.Task;
                if (!Finish) throw new OperationCanceledException();
                return r;
            }
            r.Objects.Add(GMakeObj(1, "BP_Thing_C", ("A", "IntProperty", 0x10, "01000000")));
            return r;
        }
    }

    private async Task<(SnapshotViewModel Vm, Task Capture, HeldDisconnectStub Dump)> CaptureInAThenConnectBAsync(
        bool finish, CancellationToken ct)
    {
        await SeedGameAsync("B", 1);                       // B#1, a finished snapshot
        _store.SetActiveGame("A");
        var dump = new HeldDisconnectStub { Finish = finish };
        var vm = new SnapshotViewModel(dump, _store, new MockLoggingService()) { SelectedScope = "NumericNoByte", Label = "mine" };
        vm.SetEngineState(GameState("A"));
        await DrainAsync(vm.PendingRefresh, "A's refresh");
        var capture = vm.CaptureCommand.ExecuteAsync(null);  // A#1
        await dump.Reached.Task.WaitAsync(HangBound, ct);

        vm.SetEngineState(GameState("B"));
        await DrainAsync(vm.PendingRefresh, "B's refresh");
        dump.Release.TrySetResult();
        await capture.WaitAsync(HangBound, ct);
        return (vm, capture, dump);
    }

    [Fact]
    public async Task Capture_DroppedAfterAnotherGameConnected_DeletesItsOwnPartial_NotTheOtherGamesSnapshot()
    {
        var ct = TestContext.Current.CancellationToken;

        await CaptureInAThenConnectBAsync(finish: false, ct);

        Assert.Equal("B0", Assert.Single(await _store.ListSnapshotsAsync(ct)).Label);   // B is the active game
        _store.SetActiveGame("A");
        Assert.Equal((0L, 0L), await RawRowsAsync(ct));                                 // A keeps no partial
    }

    [Fact]
    public async Task Capture_EndingAfterAnotherGameConnected_IsItsOwnGames_AndTheOtherKeepsItsOwn()
    {
        var ct = TestContext.Current.CancellationToken;
        await SeedGameAsync("B", 2);                       // with the helper's own: three of B's

        await CaptureInAThenConnectBAsync(finish: true, ct);

        Assert.Equal(3, (await _store.ListSnapshotsAsync(ct)).Count);
        _store.SetActiveGame("A");
        Assert.Equal("mine", Assert.Single(await _store.ListSnapshotsAsync(ct)).Label);
    }

    /// <summary>Counts what is asked of the connected game; <see cref="DuringBegin"/> runs inside the first question.</summary>
    private sealed class AskedStub : StubDumpService
    {
        public int Begins, Chunks;
        public Action? DuringBegin;

        public override Task<int> BeginSnapshotAsync(string dataType, CancellationToken ct = default)
        {
            Begins++;
            DuringBegin?.Invoke();
            return Task.FromResult(1);
        }

        public override Task<SnapshotChunkResult> SnapshotChunkAsync(
            string dataType, bool gameOnly, int offset, int limit,
            bool nativeC = false, bool autoSkipNoise = true,
            string numericFamily = "Any", CancellationToken ct = default)
        {
            Interlocked.Increment(ref Chunks);
            var r = new SnapshotChunkResult { Total = 1, Scanned = 1 };
            r.Objects.Add(GMakeObj(1, "BP_OfTheOtherGame_C", ("A", "IntProperty", 0x10, "01000000")));
            return Task.FromResult(r);
        }
    }

    [Theory]
    [InlineData(false)]   // while the earlier unusable snapshots are being removed
    [InlineData(true)]    // while the capture is being announced
    public async Task Capture_AnotherGameConnectedBeforeTheFirstFetch_SavesNothingOfItAsItsOwn(bool duringBegin)
    {
        var ct = TestContext.Current.CancellationToken;
        _store.SetActiveGame("A");
        long unusable = await _store.CreateSnapshotAsync(new SnapshotMeta { Label = "old", PeHash = "A" }, ct);
        await _store.FinalizeSnapshotAsync(unusable, 0, 0, ct);
        await using (var conn = new SqliteConnection(
            new SqliteConnectionStringBuilder { DataSource = _store.DatabasePath, Pooling = false }.ToString()))
        {
            await conn.OpenAsync(ct);
            await using var cmd = conn.CreateCommand();
            cmd.CommandText = "UPDATE snapshots SET is_usable=0;";
            await cmd.ExecuteNonQueryAsync(ct);
        }
        var dump = new AskedStub();
        var log = new MockLoggingService();
        var vm = new SnapshotViewModel(dump, _store, log) { SelectedScope = "NumericNoByte" };
        vm.SetEngineState(GameState("A"));
        await DrainAsync(vm.PendingRefresh, "A's refresh");
        bool switched = false;
        void ConnectB() { switched = true; vm.ClearOnDisconnect(); vm.SetEngineState(GameState("B")); }
        if (duringBegin) dump.DuringBegin = ConnectB;
        else log.OnMessage = line => { if (!switched && line.Contains("before capture")) ConnectB(); };

        await vm.CaptureCommand.ExecuteAsync(null).WaitAsync(HangBound, ct);
        await DrainAsync(vm.PendingRefresh, "B's refresh");

        Assert.True(switched);
        Assert.Equal(duringBegin ? 1 : 0, dump.Begins);
        Assert.Equal(0, dump.Chunks);
        _store.SetActiveGame("A");
        Assert.Equal((0L, 0L), await RawRowsAsync(ct));
    }

    // ---- [SNAPROW-GATE-PICKS-2026-12-30] a row's address belongs to the snapshot it came from, not to the pick on screen ----

    /// <summary>#1 and #2 from an earlier launch of game G, #3 and #4 from the live one.</summary>
    private async Task<SnapshotViewModel> TwoLaunchesVmAsync(CancellationToken ct)
    {
        _store.SetActiveGame("G");
        string[] sessions = { "G-OLD", "G-OLD", "G-T", "G-T" };
        for (int i = 0; i < sessions.Length; i++)
        {
            long id = await _store.CreateSnapshotAsync(
                new SnapshotMeta { Label = $"s{i + 1}", PeHash = "G", GameSessionId = sessions[i] }, ct);
            await _store.WriteChunkAsync(id, new[] { GMakeObj(1, "BP_Player_C",
                ("HP", "IntProperty", 0x20, $"0{i + 1}000000"), ("Def", "IntProperty", 0x24, "0A000000")) }, ct);
            await _store.FinalizeSnapshotAsync(id, 1, 2, ct);
        }
        var vm = new SnapshotViewModel(new CaptureStub(), _store, new MockLoggingService());
        vm.SetEngineState(GameState("G"));
        await DrainAsync(vm.PendingRefresh, "SetEngineState refresh");
        return vm;
    }

    [Fact]
    public async Task DiffRowActions_FollowTheRowsOwnSnapshot_NotTheNewPick()
    {
        var vm = await TwoLaunchesVmAsync(TestContext.Current.CancellationToken);
        vm.DiffA = vm.Snapshots.First(s => s.Id == 1);
        vm.DiffB = vm.Snapshots.First(s => s.Id == 2);
        await vm.RunDiffCommand.ExecuteAsync(null);
        Assert.NotEmpty(vm.DiffRows);

        vm.DiffB = vm.Snapshots.First(s => s.Id == 4);     // picked, not run: the rows are still the old launch's

        Assert.False(vm.CanUseDiffRowActions);
        Assert.False(vm.CanLocateDiffRowInGWorld);
    }

    [Fact]
    public async Task DiffRowActions_AfterASwappedDiff_FollowTheNewerSnapshot()
    {
        var vm = await TwoLaunchesVmAsync(TestContext.Current.CancellationToken);
        vm.DiffA = vm.Snapshots.First(s => s.Id == 4);
        vm.DiffB = vm.Snapshots.First(s => s.Id == 1);     // Old newer than New: the diff swaps them
        await vm.RunDiffCommand.ExecuteAsync(null);
        Assert.NotEmpty(vm.DiffRows);

        Assert.True(vm.CanUseDiffRowActions);
        vm.ClearOnDisconnect();
        Assert.False(vm.CanUseDiffRowActions);
    }

    [Fact]
    public async Task GroupRowActions_FollowTheCandidatesOwnSnapshot_NotThePick()
    {
        var vm = await TwoLaunchesVmAsync(TestContext.Current.CancellationToken);
        vm.IsGroupMode = true;
        vm.GroupCompareSnapshot = null;
        vm.GroupSnapshot = vm.Snapshots.First(s => s.Id == 1);
        vm.GroupInputs[0].ScanType = ValueScanType.Exact; vm.GroupInputs[0].Value = "1";
        vm.GroupInputs[1].ScanType = ValueScanType.Exact; vm.GroupInputs[1].Value = "10";
        await vm.RunGroupMatchCommand.ExecuteAsync(null);
        Assert.NotEmpty(vm.GroupCandidates);

        vm.GroupSnapshot = vm.Snapshots.First(s => s.Id == 4);
        Assert.False(vm.CanUseGroupRowActions);

        vm.GroupInputs[0].Value = "4";
        await vm.RunGroupMatchCommand.ExecuteAsync(null);
        Assert.NotEmpty(vm.GroupCandidates);
        vm.GroupSnapshot = vm.Snapshots.First(s => s.Id == 1);
        Assert.True(vm.CanUseGroupRowActions);             // the rows are the live launch's whatever is picked
    }
}
