namespace UE5DumpUI.Models;

/// <summary>
/// Result of a paginated object list query.
/// </summary>
public sealed class ObjectListResult
{
    public int Total { get; init; }
    /// <summary>Number of GObject indices the server actually scanned (for proper pagination advancement).</summary>
    public int Scanned { get; init; }
    /// <summary>True when a server-side search hit its result cap — more matches exist than
    /// were returned. Only set by <c>search_objects</c>; the paginated list load leaves it false.</summary>
    public bool Truncated { get; init; }
    /// <summary>[FERN-REVIEW-REST-2026-12-23] The search was cut short before it had read every object: more may match.
    /// Only set by <c>search_objects</c>; false from an older DLL.</summary>
    public bool Aborted { get; init; }
    public List<UObjectNode> Objects { get; init; } = new();
}
