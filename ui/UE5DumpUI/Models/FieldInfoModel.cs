namespace UE5DumpUI.Models;

/// <summary>
/// Represents a single field/property within a UClass.
/// Includes extended type metadata populated by WalkClassEx.
/// </summary>
public sealed class FieldInfoModel
{
    public string Address { get; init; } = "";
    /// <summary>[W4-HEXSORT] <see cref="Address"/> as a ulong, for the AOT-safe numeric column sort (0 when
    /// empty or unparseable, so those rows sort first) -- the InstanceResult / RelatedObject.AddressValue idiom.</summary>
    public ulong AddressValue =>
        ulong.TryParse(Address.Replace("0x", "", System.StringComparison.OrdinalIgnoreCase),
            System.Globalization.NumberStyles.HexNumber, null, out var v) ? v : 0UL;
    public string Name { get; init; } = "";
    public string TypeName { get; init; } = "";
    public int Offset { get; init; }
    public int Size { get; init; }

    // Extended type metadata (from walk_class JSON)
    public string StructType { get; init; } = "";        // StructProperty -> UScriptStruct name
    public string ObjClassName { get; init; } = "";      // Object-family property -> its PropertyClass (for a
                                                         // ClassProperty that is `Class`, the VALUE's class)
    public string InnerType { get; init; } = "";         // ArrayProperty -> inner element type
    public string InnerStructType { get; init; } = "";   // ArrayProperty of struct -> struct name
    public string InnerObjClass { get; init; } = "";     // ArrayProperty / OptionalProperty of the object family -> class name
    // [SDK-CONTAINER-OBJCLASS] The PropertyClass of a Map key / value and a Set element of the object family.
    public string KeyObjClass { get; init; } = "";
    public string ValueObjClass { get; init; } = "";
    public string ElemObjClass { get; init; } = "";
    public string KeyType { get; init; } = "";           // MapProperty -> key type
    public string KeyStructType { get; init; } = "";     // MapProperty key struct name
    public string ValueType { get; init; } = "";         // MapProperty -> value type
    public string ValueStructType { get; init; } = "";   // MapProperty value struct name
    public string ElemType { get; init; } = "";          // SetProperty -> element type
    public string ElemStructType { get; init; } = "";    // SetProperty element struct name
    public string EnumName { get; init; } = "";          // EnumProperty/ByteProperty -> UEnum name
    // [USMAP-ENUM-SIGNEDNESS] an EnumProperty's UnderlyingProp type (e.g. Int8Property); "" from an older DLL, or
    // when the DLL's read did not validate
    public string EnumUnderlyingType { get; init; } = "";
    // [A4-USMAP-CONTAINER-ENUM] a container inner's UEnum (a TEnumAsByte or an EnumProperty inner); "" when none
    public string InnerEnumName { get; init; } = "";     // ArrayProperty / OptionalProperty inner
    public string ElemEnumName { get; init; } = "";      // SetProperty element
    public string KeyEnumName { get; init; } = "";       // MapProperty key
    public string ValueEnumName { get; init; } = "";     // MapProperty value
    // [USMAP-NESTED-CONTAINER-2026-12-30] A container inner that is a container itself, or an enum wider than a byte, as a
    // field of its own (its type, size and the metadata here; no name). Null for any other, and from an older DLL.
    public FieldInfoModel? InnerOf { get; init; }        // ArrayProperty / OptionalProperty inner
    public FieldInfoModel? ElemOf { get; init; }         // SetProperty element
    public FieldInfoModel? KeyOf { get; init; }          // MapProperty key
    public FieldInfoModel? ValueOf { get; init; }        // MapProperty value
    // [SDK-METACLASS] a ClassProperty's / SoftClassProperty's MetaClass (the class it holds a subclass of); "" when
    // the DLL did not send it (older DLL, or a read that did not validate)
    public string MetaClassName { get; init; } = "";     // the field itself
    public string InnerMetaClass { get; init; } = "";    // ArrayProperty / OptionalProperty inner
    public string KeyMetaClass { get; init; } = "";      // MapProperty key
    public string ValueMetaClass { get; init; } = "";    // MapProperty value
    public string ElemMetaClass { get; init; } = "";     // SetProperty element
    public int BoolFieldMask { get; init; }              // BoolProperty -> FieldMask byte

    // Reflection / layout metadata (feed the auto-detect scorer)
    public ulong PropertyFlags { get; init; }            // CPF_* flags (SaveGame/BlueprintVisible/Net/Transient/EditConst/...); 0 when absent
    public int ArrayDim { get; init; } = 1;              // Static C-array dim (Type Foo[N]); 1 = scalar. Full footprint = Size * ArrayDim.
    /// <summary>The type as Class Struct shows it: a fixed array with its count, as Dump Explorer writes it.</summary>
    public string TypeText => ArrayDim > 1
        ? string.Create(System.Globalization.CultureInfo.InvariantCulture, $"{TypeName}[{ArrayDim}]") : TypeName;
}
