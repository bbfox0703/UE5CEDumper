using System;
using System.IO;
using System.IO.Pipes;
using System.Text.Json.Nodes;
using System.Threading.Tasks;
using UE5DumpUI.Core;
using UE5DumpUI.Services;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// `PipeTransportStats` placement: what counts as time spent in the pipe, and what does not.
///
/// <para><b>The placement.</b> The `finally` in `PipeClient.SendAsync` that records a
/// request's transport time wraps the whole send, not only the await on the response: the
/// write-lock wait, `WriteLineAsync` and every throw out of the IOException classifier
/// count too. Without that, a request that DIED IN THE WRITE would contribute 0 ms, and
/// the IPC average would flatter itself precisely when the pipe misbehaves.</para>
///
/// <para><b>The other half.</b> The not-connected guard sits ABOVE the timer on
/// purpose — nothing was sent, so there is no transport time to attribute, and a 0 ms
/// sample would deflate the average just as dropped write-failures would inflate it. If
/// the timer ever drifts above the guard, every refusal starts logging a 0 ms call and
/// this test fails.</para>
///
/// <para>The accumulator is the process's, so these run beside no other test that sends.</para>
/// </summary>
[Collection(nameof(PipeTransportStatsAlone))]
public class PipeTransportStatsPlacementTests
{
    private sealed class NoopLog : ILoggingService
    {
        public void Info(string message) { }
        public void Warn(string message) { }
        public void Error(string message) { }
        public void Error(string message, Exception ex) { }
        public void Debug(string message) { }
        public void Info(string category, string message) { }
        public void Warn(string category, string message) { }
        public void Error(string category, string message) { }
        public void Error(string category, string message, Exception ex) { }
        public void Debug(string category, string message) { }
        public void StartProcessMirror(string processName) { }
        public void StopProcessMirror() { }
    }

    [Fact]
    public async Task ARefusalWithNothingSent_IsNotCountedAsTransport()
    {
        // Never connected, so SendAsync throws from the guard ABOVE the timer.
        using var client = new PipeClient(new NoopLog(), "T");
        var before = PipeTransportStats.Snapshot();

        await Assert.ThrowsAsync<PipeNotConnectedException>(
            () => client.SendAsync(new JsonObject { ["cmd"] = "ping" },
                                   TestContext.Current.CancellationToken));

        var after = PipeTransportStats.Snapshot();
        Assert.Equal(before.Calls, after.Calls);
    }

    // [AC13-STEP4-2026-08-23] The server needs a buffer: the writer sends its byte-order mark while it connects, and
    // without one that write waits for a reader.
    [Fact]
    public async Task ARequestThatDiesInTheWrite_IsCountedAsTransport()
    {
        var ct = TestContext.Current.CancellationToken;
        string name = "UE5DumpStatsTest_" + Guid.NewGuid().ToString("N");
        using var server = new NamedPipeServerStream(name, PipeDirection.InOut, 1, PipeTransmissionMode.Byte, PipeOptions.Asynchronous, 65536, 65536);
        var accepted = server.WaitForConnectionAsync(ct);
        using var client = new PipeClient(new NoopLog(), "T") { WritesTo = _ => new FailsAfter(TimeSpan.FromMilliseconds(200)) };
        await client.ConnectAsync(name, ct).WaitAsync(TimeSpan.FromSeconds(10), ct);
        await accepted.WaitAsync(TimeSpan.FromSeconds(10), ct);
        var before = PipeTransportStats.Snapshot();

        await Assert.ThrowsAsync<IOException>(() => client.SendAsync(new JsonObject { ["cmd"] = "ping" }, ct));

        var after = PipeTransportStats.Snapshot();
        Assert.Equal(before.Calls + 1, after.Calls);
        Assert.InRange(after.Ms - before.Ms, 150, 10_000);   // the time the write took, not 0
    }

    private sealed class FailsAfter(TimeSpan delay) : MemoryStream
    {
        public override bool CanSeek => false;
        public override async ValueTask WriteAsync(ReadOnlyMemory<byte> buffer, System.Threading.CancellationToken ct = default)
        {
            await Task.Delay(delay, ct);
            throw new IOException("the write failed");
        }
    }

    [Fact]
    public void Snapshot_IsMonotonicAndConvertsTicksToMilliseconds()
    {
        // Callers DIFFERENCE two snapshots rather than resetting, so a later snapshot may
        // never report fewer calls or less time than an earlier one — that is what makes
        // concurrent DiagnosticsProbe windows safe. Record a known tick count and check
        // both the monotonicity and the tick -> ms conversion.
        var before = PipeTransportStats.Snapshot();
        long ticks = System.Diagnostics.Stopwatch.Frequency / 100;   // exactly 10 ms
        PipeTransportStats.Record(ticks);
        var after = PipeTransportStats.Snapshot();

        Assert.Equal(before.Calls + 1, after.Calls);
        Assert.True(after.Ms >= before.Ms, "the accumulator must never go backwards");
        Assert.InRange(after.Ms - before.Ms, 9.0, 11.0);
    }
}

[CollectionDefinition(nameof(PipeTransportStatsAlone), DisableParallelization = true)]
public sealed class PipeTransportStatsAlone { }
