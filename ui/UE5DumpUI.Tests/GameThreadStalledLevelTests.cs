using UE5DumpUI.Helpers;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// Pins that the "game thread paused" banner is one combined latch fed by every
/// per-response observation from both lanes, not two independent per-lane edge
/// latches. The decisive test is the resume case two per-lane latches get wrong —
/// one lane sees the pause, then goes idle while the OTHER lane carries traffic
/// after the game resumes.
/// </summary>
public class GameThreadStalledLevelTests
{
    [Fact]
    public void ClearsOnResume_WhenTheOtherLaneCarriesTrafficAfterAnIdleLaneSawThePause()
    {
        var level = new GameThreadStalledLevel();

        // Bulk lane observes the pause mid-scan → raise ON.
        Assert.Equal((bool?)true, level.Observe(true));

        // Bulk goes idle. After the game resumes the interactive lane observes
        // "not stalled". With two independent per-lane latches this would never raise
        // (the interactive lane's own last value is already false), so the banner
        // would stick ON. One combined latch clears it.
        Assert.Equal((bool?)false, level.Observe(false));
    }

    [Fact]
    public void DedupesRepeatObservations_SoAPagingBurstDoesNotSpam()
    {
        var level = new GameThreadStalledLevel();
        Assert.Equal((bool?)true, level.Observe(true));
        Assert.Null(level.Observe(true));    // unchanged → no raise
        Assert.Null(level.Observe(true));
        Assert.Equal((bool?)false, level.Observe(false));
        Assert.Null(level.Observe(false));
    }

    [Fact]
    public void NegativeControl_FreshLevelIsNotStalled_SoAFirstNotStalledDoesNotRaise()
    {
        var level = new GameThreadStalledLevel();
        Assert.Null(level.Observe(false));   // already false — no spurious OFF
    }

    /// <summary>Each lane's read loop raises from its own thread. One held up between its reading and its raise must not
    /// deliver a level the other lane has already ended.</summary>
    [Fact]
    public async Task ARaiseHeldUp_IsNotOvertakenByTheOtherLanes()
    {
        var level = new GameThreadStalledLevel();
        var raised = new System.Collections.Concurrent.ConcurrentQueue<bool>();
        using var inRaise = new ManualResetEventSlim();
        using var goOn = new ManualResetEventSlim();

        var ct = TestContext.Current.CancellationToken;
        var bulk = Task.Run(() => level.Observe(true, v => { inRaise.Set(); goOn.Wait(ct); raised.Enqueue(v); }), ct);
        inRaise.Wait(ct);
        var interactive = Task.Run(() => level.Observe(false, raised.Enqueue), ct);
        await Task.WhenAny(interactive, Task.Delay(300, ct));   // it may have to wait for the first
        goOn.Set();
        await Task.WhenAll(bulk, interactive);

        Assert.Equal(new[] { true, false }, raised);   // the last word is that the game runs
    }

    [Fact]
    public void Forgetting_the_level_says_so_and_the_next_stall_raises_again()
    {
        var level = new GameThreadStalledLevel();
        Assert.Equal((bool?)true, level.Observe(true));
        Assert.Null(level.Observe(true));    // steady ON

        Assert.Equal((bool?)false, level.Observe(false));   // what a (re)connect observes

        // Without it this would be suppressed as unchanged: the first observation after
        // a connect must raise even if the game was already paused.
        Assert.Equal((bool?)true, level.Observe(true));
    }
}
