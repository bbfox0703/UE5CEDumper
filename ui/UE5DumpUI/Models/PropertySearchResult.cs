using System.Linq;
using CommunityToolkit.Mvvm.ComponentModel;

namespace UE5DumpUI.Models;

/// <summary>
/// A single property match from the search_properties command.
///
/// Results are deduped by (definingClass, propName, offset)
/// so a field declared on AActor and inherited by 4823 children only
/// emits one row keyed by the defining class. <see cref="ClassName"/>
/// and <see cref="DefiningClassName"/> will be the same value after
/// dedup; both are exposed to keep wire forward-compat in case the
/// dedup story changes (e.g. a future "Show inheritance expanded"
/// toggle could emit one row per inheriting class).
/// </summary>
public partial class PropertySearchMatch : ObservableObject
{
    public string ClassName { get; set; } = "";
    public string ClassAddr { get; set; } = "";
    public string ClassPath { get; set; } = "";

    /// <summary>
    /// FProperty* address (UProperty* on UE4 &lt;4.25) — the key for
    /// find_property_xrefs ("which methods use this field?"). Emitted by
    /// search_properties / search_properties_batch; empty from an older DLL.
    /// </summary>
    public string FieldAddr { get; set; } = "";
    public string SuperName { get; set; } = "";
    public string PropName { get; set; } = "";
    public string PropType { get; set; } = "";
    public int PropOffset { get; set; }
    public int PropSize { get; set; }

    /// <summary>How many values the property holds (<c>int Stats[4]</c>); 1 for any other, and from an older DLL.
    /// search_properties sends a row for each value, named <c>Stats[2]</c> and at its own offset; search_properties_batch
    /// sends the property once, at its first.</summary>
    public int ArrayDim { get; set; } = 1;
    public string StructType { get; set; } = "";
    public string InnerType { get; set; } = "";
    public string Preview { get; set; } = "";

    /// <summary>CPF_* reflection flags (SaveGame / BlueprintVisible /
    /// EditorOnly / …). 0 when absent (older DLL or all-default field).
    /// Feeds the auto-detect scorer's PropertyFlags gating.</summary>
    public ulong PropertyFlags { get; set; }

    /// <summary>
    /// FBoolProperty FieldMask — the single bit this bool owns inside the byte
    /// at <see cref="PropOffset"/>. <b>0 means "no single bit known"</b>: the
    /// DLL emits <c>bool_mask</c> only after reading <c>FieldSize == 1</c> with a
    /// single-bit mask, so a native bool, an UNRESOLVED layout (the probe missed) and
    /// an older DLL all arrive as 0. Only <see cref="BoolNative"/> makes a 0 safe to
    /// write whole. [BOOL-NATIVE-SEARCH]
    ///
    /// <para>Because the mask is only ever reported for a <c>FieldSize == 1</c>
    /// property, the bit is necessarily in the byte at <see cref="PropOffset"/> —
    /// there is no second byte for a <c>ByteOffset</c> to select. That is why the
    /// mask travels alone and no byte offset accompanies it.</para>
    ///
    /// <para>Consumed by <see cref="FreezeScriptParams.BoolFieldMask"/>. Without
    /// it, a freeze on a packed bool would write the whole byte 16×/sec: up to 7 sibling
    /// bools clobbered, and when the mask is not <c>0x01</c> the intended bool
    /// would never be set at all.</para>
    /// </summary>
    public int BoolFieldMask { get; set; }

    /// <summary>The DLL's <c>bool_native</c>: this BoolProperty is a NATIVE bool that owns its
    /// whole byte, so a whole-byte write is right. False for a packed bool (see
    /// <see cref="BoolFieldMask"/>), for an unresolved layout, and for a DLL older than the
    /// key -- all three must not be written whole. [BOOL-NATIVE-SEARCH]</summary>
    public bool BoolNative { get; set; }

    // === Inheritance-aware fields ===
    public string DefiningClassName { get; set; } = "";
    public string DefiningClassAddr { get; set; } = "";
    public string DefiningClassPath { get; set; } = "";
    /// <summary>Number of OTHER classes (excludes the defining class
    /// itself) that inherit this field at the same offset. 0 means
    /// the property is unique to this class -- often a strong
    /// signal that it's a game-specific addition rather than an
    /// engine inherited field.</summary>
    public int InheritedByCount { get; set; }

    /// <summary>
    /// True when this row is a synthetic dotted-path leaf found by the
    /// opt-in deep descent into nested struct members + struct-
    /// typed container elements. For these <see cref="PropName"/> is a dotted
    /// path (e.g. "SaveSlotList[].MsTuneData.GP"), <see cref="ClassName"/> is
    /// the OWNING class (so Find Instances works), and <see cref="FieldAddr"/>
    /// is the leaf FProperty* (so Find Funcs works). There is no single
    /// class-absolute address, so Copy Offset / Freeze are hidden for these
    /// rows (see <see cref="ShowScalarActions"/>).
    /// </summary>
    public bool IsNested { get; set; }

    /// <summary>
    /// Gates the row's Copy Offset + Freeze buttons. Nested (deep) matches
    /// have a dotted path rather than a class-absolute offset, so those two
    /// actions don't apply — only finder (locate live instances of the
    /// owning class) + Find Funcs (xref the leaf FProperty) make sense.
    /// </summary>
    public bool ShowScalarActions => !IsNested;

    internal const string KeyNestedNoAction = "str.PropertySearch.NestedNoAction";
    internal const string KeyArrayValue = "str.PropertySearch.ArrayValue";
    internal const string KeyArrayValueOfMany = "str.PropertySearch.ArrayValueOfMany";

    /// <summary>[LEAD-PROPSEARCH-TOPTIONAL-LEAVES] Why Copy Offset / Freeze / Force did nothing on a nested row. Past a
    /// container its offset is the element struct's, not the class's; inside a TOptional&lt;FStruct&gt; it is the
    /// optional's storage, which may hold no value; and its dotted name is no field of the class for Force to
    /// resolve.</summary>
    public string NestedActionRefusedText => Helpers.AobMakerStatus.Say(KeyNestedNoAction,
        "Not done: {0} is a nested field. Copy Offset, Freeze and Force act on a class's own fields: past a container "
        + "its offset is the element's, and inside an optional it may hold no value. List the class's instances with "
        + "finder, then drill the path in Live Walker.", PropName);

    // === Force-field (Solide) per-row action gates ===
    // A direct (non-nested) row can be held by the DLL force-and-hold worker.
    // The kind is decided by the reflected property type.

    /// <summary>Row is a BoolProperty → "Force ON / OFF" applies.</summary>
    public bool CanForceBool => ShowScalarActions && PropType == "BoolProperty";

    /// <summary>Row is a strong ObjectProperty or a WeakObjectProperty → "Force → null" applies.
    /// A weak pointer is held at UE's own reset value: SerialNumber 0 is its null, so a weak
    /// pointer whose index is 0 still resolves to null, not to GObjects[0]. Soft / Lazy pointers are
    /// excluded, because their asset path / GUID re-resolves the pointer, so a null would not
    /// hold. The DLL gate is Solide::ObjectNullShapeFor. [VND583-DOC D7-04]</summary>
    public bool CanForceNull => ShowScalarActions && PropType is "ObjectProperty" or "WeakObjectProperty";

    /// <summary>Row is a DLL-supported numeric type → "Force value…" applies.</summary>
    public bool CanForceNumeric => ShowScalarActions && PropType is
        "FloatProperty" or "DoubleProperty" or "IntProperty" or "Int64Property"
        or "ByteProperty" or "Int8Property";

    /// <summary>Any Force action applies to this row (gates the context submenu).</summary>
    public bool CanForceAny => CanForceBool || CanForceNull || CanForceNumeric;

    /// <summary>
    /// Tooltip for the Property column. Empty for a normal direct field;
    /// for one value of a fixed array it says of how many;
    /// for a nested (deep) match it explains the dotted path is a drill
    /// route, not a directly-addressable field, and points at how to reach
    /// a live value.
    /// </summary>
    public string? PropNameTooltip => IsNested
        ? $"Nested field reached via {PropName} on {ClassName}.\n" +
          "This path crosses struct/container members, so it has no single " +
          "class-absolute address. Use finder to list instances of the owning " +
          "class, then Value Search (by value) or Live Walker (drill the path) " +
          "to reach a live value."
        : ArrayDim > Constants.MaxArrayValueRows
        ? Helpers.AobMakerStatus.Say(KeyArrayValueOfMany,
            "One of the {1} values of {0}, an array of a fixed length. A search lists the first {2}: for a later one, search "
            + "for its own name, up to {0}[{3}].",
            Helpers.FixedArrays.PropertyName(PropName), ArrayDim, Constants.MaxArrayValueRows, ArrayDim - 1)
        : ArrayDim > 1
        ? Helpers.AobMakerStatus.Say(KeyArrayValue, "One of the {1} values of {0}, an array of a fixed length.",
            Helpers.FixedArrays.PropertyName(PropName), ArrayDim)
        : null;  // null => no tooltip popup on plain direct-field rows

    /// <summary>Display-friendly offset as hex.</summary>
    public string OffsetHex => $"0x{PropOffset:X}";

    /// <summary>Combined type display (e.g. "StructProperty (FVector)" or "ArrayProperty [ObjectProperty]").</summary>
    public string TypeDisplay
    {
        get
        {
            if (!string.IsNullOrEmpty(StructType))
                return $"{PropType} ({StructType})";
            if (!string.IsNullOrEmpty(InnerType))
                return $"{PropType} [{InnerType}]";
            return PropType;
        }
    }

    /// <summary>
    /// Compact inheritance hint shown next to ClassName in the DataGrid.
    /// "(unique)" when only one class has this field; "+N inherited"
    /// for a field shared with N children. Empty when count == 0 and
    /// we want the column to stay clean.
    /// </summary>
    public string InheritanceBadge => InheritedByCount switch
    {
        0   => "",            // unique to this class -- no badge needed
        1   => "+1 inheritor",
        _   => $"+{InheritedByCount} inheritors",
    };

    /// <summary>
    /// Tooltip explaining the inheritance relationship -- shows the
    /// defining class path so the user can see whether it's an engine
    /// (/Script/Engine.*) or game (/Game/* /Script/MyGame.*) field.
    /// </summary>
    public string InheritanceTooltip => InheritedByCount == 0
        ? $"This property is unique to {ClassName} -- likely a " +
          $"game-specific field rather than an engine inheritance.\n" +
          $"Path: {ClassPath}"
        : $"Defined on {DefiningClassName} (at offset {OffsetHex}); " +
          $"inherited by {InheritedByCount} subclass(es). Writing to " +
          $"this offset on any instance of {DefiningClassName} (or any " +
          $"subclass) has identical effect.\n" +
          $"Path: {DefiningClassPath}";

    /// <summary>Batch "Find Funcs" result: which UFunctions reference this
    /// property. Format "N · func1, func2[, …]" / "0" / "—" / "" (not run).</summary>
    [ObservableProperty] private string _xrefInfo = "";
}

/// <summary>
/// Result set from the search_properties command.
/// </summary>
public class PropertySearchResult
{
    public int Total { get; set; }
    public int ScannedClasses { get; set; }
    /// <summary>Objects the DLL actually walked — NOT the pool size: carrying the full
    /// GObjects count regardless of where the walk stopped would make a capped search
    /// claim a complete sweep.</summary>
    public int ScannedObjects { get; set; }
    /// <summary>The DLL stopped at the result cap: more matches exist beyond this set.
    /// A client-side filter over these rows is therefore filtering a PAGE.</summary>
    public bool Truncated { get; set; }
    /// <summary>The walk was cancelled (client gone / shutdown) — the set is partial
    /// for a different reason than <see cref="Truncated"/>.</summary>
    public bool Aborted { get; set; }
    public List<PropertySearchMatch> Results { get; set; } = new();
}

/// <summary>
/// Per-query envelope inside a <see cref="PropertySearchBatchResult"/>.
/// Mirrors the DLL-side `per_query[i]` shape.
/// </summary>
public class PropertySearchQueryEnvelope
{
    public string Query { get; set; } = "";
    public int MatchCount { get; set; }
    /// <summary>
    /// This query stopped at the per-query cap: more matches exist for it. Per-query and not
    /// per-batch, because the shared walk only stops once EVERY query is full — one seed keyword
    /// can be capped while another swept the whole pool.
    /// <para>
    /// Parsed here as on the single-query path: without it the two discovery panels would
    /// present a capped page as the whole pool.
    /// </para>
    /// </summary>
    public bool Truncated { get; set; }
    public List<PropertySearchMatch> Results { get; set; } = new();
}

/// <summary>
/// Result set from the search_properties_batch command. Walks GObjects
/// + class fields ONCE for N queries — see DLL-side SearchPropertiesBatch
/// for the speedup rationale (~30x on a 36-query / 4400-class game).
/// Order of <see cref="PerQuery"/> matches the input queries[] order;
/// callers can therefore index by position or by matching the
/// envelope's <see cref="PropertySearchQueryEnvelope.Query"/> field.
/// </summary>
public class PropertySearchBatchResult
{
    public int QueryCount { get; set; }
    public int Total { get; set; }
    public int ScannedClasses { get; set; }
    public int ScannedObjects { get; set; }
    /// <summary>The shared walk was cancelled (client gone / shutdown), so every query's set is
    /// partial for a different reason than <see cref="PropertySearchQueryEnvelope.Truncated"/>.</summary>
    public bool Aborted { get; set; }
    public List<PropertySearchQueryEnvelope> PerQuery { get; set; } = new();

    /// <summary>Queries that hit their cap. Empty when the sweep was complete.</summary>
    public List<string> TruncatedQueries =>
        PerQuery.Where(q => q.Truncated).Select(q => q.Query).ToList();
}
