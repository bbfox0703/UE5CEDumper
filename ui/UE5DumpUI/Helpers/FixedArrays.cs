using System;
using System.Collections.Generic;
using System.Linq;
using System.Text.RegularExpressions;
using UE5DumpUI.Models;

namespace UE5DumpUI.Helpers;

/// <summary>
/// [FIXED-ARRAY-PAST-FIRST-2026-12-23] A property declared as an array (<c>int Stats[3]</c>) is ONE row of a walk that
/// holds a row for each value (<see cref="LiveFieldValue.FixedElements"/>). The values lie side by side in the owner
/// itself, so a value's row is an ordinary field of the owner at its own offset, named <c>Stats[1]</c>: nothing about
/// it goes through a pointer. Whatever reads a walk by row therefore either wants the values in place of the property
/// (<see cref="Expand"/>) or has to find one of them by name (<see cref="WithElements"/>).
/// </summary>
public static partial class FixedArrays
{
    /// <summary>The rows with each fixed array replaced by its values. A value that is in <paramref name="rows"/> beside
    /// its array (the grid of an opened one) is there once. The same list when there is no fixed array in it.</summary>
    public static List<LiveFieldValue> Expand(IReadOnlyList<LiveFieldValue> rows)
    {
        if (!rows.Any(HoldsValues)) return rows as List<LiveFieldValue> ?? new List<LiveFieldValue>(rows);
        var opened = new HashSet<(string, int)>();
        foreach (var array in rows.Where(HoldsValues))
            foreach (var value in array.FixedElements!) opened.Add((value.Name, value.Offset));
        var flat = new List<LiveFieldValue>(rows.Count + opened.Count);
        foreach (var row in rows)
        {
            if (HoldsValues(row)) flat.AddRange(row.FixedElements!);
            else if (!row.IsFixedElement || !opened.Contains((row.Name, row.Offset))) flat.Add(row);
        }
        return flat;
    }

    /// <summary>Every row, each fixed array followed by its values: for finding a row by its name.</summary>
    public static IEnumerable<LiveFieldValue> WithElements(IEnumerable<LiveFieldValue> rows)
    {
        foreach (var row in rows)
        {
            yield return row;
            if (!HoldsValues(row)) continue;
            foreach (var value in row.FixedElements!) yield return value;
        }
    }

    /// <summary>What a field is told apart by across snapshots: the first value of a fixed array under the property's own
    /// name, which is how a DLL that captured only that value named it. For joining, never for showing.
    /// <para>A path can also hold the element of a container, and where a fixed array is of containers the two stand side
    /// by side: <c>Banks[1][0].Tunes</c>. A 0 after another place therefore stays (as <c>[00]</c>), or the first element of
    /// one bank would be the same as an element of the first bank.</para></summary>
    public static string JoinName(string name) => !name.Contains("[0]", StringComparison.Ordinal) ? name : name
        .Replace("[0][0]", "", StringComparison.Ordinal)
        .Replace("][0]", "][00]", StringComparison.Ordinal)
        .Replace("[0]", "", StringComparison.Ordinal);

    /// <summary><see cref="JoinName"/> of a column, in SQL.</summary>
    public static string JoinNameSql(string column) =>
        $"REPLACE(REPLACE(REPLACE({column},'[0][0]',''),'][0]','][00]'),'[0]','')";

    /// <summary>The property a value is of: <c>Stats[2]</c> is one of <c>Stats</c>. For a name that goes through no
    /// container: the numbers in it are then all places in fixed arrays.</summary>
    public static string PropertyName(string valueName) => Indexes().Replace(valueName, "");

    /// <summary>True for a value past the first of its array, by the same kind of name.</summary>
    public static bool IsPastFirst(string valueName) =>
        Indexes().Matches(valueName).Any(m => !m.ValueSpan.SequenceEqual("[0]"));

    [GeneratedRegex(@"\[\d+\]")]
    private static partial Regex Indexes();

    private static bool HoldsValues(LiveFieldValue row) => row.IsFixedArray && row.FixedElements is { Count: > 0 };
}
