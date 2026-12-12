using System.Collections.Generic;

namespace UE5DumpUI.Models;

/// <summary>
/// [LW-OWNED-OBJECTS] What <c>find_objects_with_outer</c> answered: the objects whose Outer is one object, in
/// object-array order. That is ownership no reflected field need show -- a GameInstance's subsystems are held in a C++
/// map with no property, so neither its fields nor Find Refs list them.
/// </summary>
public sealed class OwnedObjectsResult
{
    public List<InstanceResult> Objects { get; init; } = new();
    /// <summary>The object array's size when the walk began.</summary>
    public int Scanned { get; init; }
    /// <summary>More objects have this Outer than the list holds.</summary>
    public bool Truncated { get; init; }
    /// <summary>The walk was cut short: the list is partial.</summary>
    public bool Aborted { get; init; }
}
