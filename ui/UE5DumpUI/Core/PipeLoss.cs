using System;
using System.IO;

namespace UE5DumpUI.Core;

/// <summary>A request made while no game is connected. An <see cref="InvalidOperationException"/> like a refusal by the
/// DLL, so a handler of those still takes it; its own type, so a loop can tell the two apart.</summary>
public sealed class PipeNotConnectedException() : InvalidOperationException("Not connected to pipe server");

/// <summary>What a failed request says about the requests after it.</summary>
public static class PipeLoss
{
    /// <summary>True when the work is over rather than one item of it failed: the caller cancelled, the connection broke
    /// under the request, or it was gone before the request. A loop that takes such a failure for a bad item
    /// fails every item after it too, and publishes a file with little in it.</summary>
    public static bool EndsTheWork(Exception ex) => ex is OperationCanceledException or IOException or PipeNotConnectedException;
}
