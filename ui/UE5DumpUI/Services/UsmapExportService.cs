using UE5DumpUI.Core;
using UE5DumpUI.Models;

namespace UE5DumpUI.Services;

/// <summary>
/// Generates USMAP binary mapping files compatible with FModel/CUE4Parse.
/// Format: USMAP v4 (ExplicitEnumValues), uncompressed.
///
/// <para><b>The declared version and the emitted layout must agree.</b> A v4 reader desynchronises on
/// a body without <c>bHasVersionInfo</c>, with a <c>uint8</c> enum member count or with a 2-byte
/// ArrayDim, and the first does it before a single name is read. The layout below is checked byte
/// for byte against the two canonical writers vendored in this repo:
/// <c>vendor/RE-UE4SS/UE4SS/src/USMapGenerator/Generator.cpp</c> and
/// <c>vendor/Dumper-7/Dumper/Generator/Private/Generators/MappingGenerator.cpp</c>. Both emit v4.
/// Read them before touching this format again.</para>
/// <para>Two places where this writer follows them.
/// (1) An enum's REAL underlying property, as both canonical writers write it, from the walker's
/// enum_underlying. Only when that is missing (an older DLL, a read that did not validate) or its width
/// disagrees with the enum's size does it fall back to the size (1/2/4/8 -> Byte/UInt16/Int/Int64), which is the
/// width a consumer deserializes but not its signedness. [A4-USMAP-ENUM-UNDERLYING] [USMAP-ENUM-SIGNEDNESS]
/// (2) A container's TEnumAsByte inner (Array / Optional, Set, Map key and value) takes the canonical
/// [26][0][enumName] too. The walker publishes each inner's own UEnum (inner_enum / elem_enum / key_enum /
/// value_enum), and an EnumProperty inner carries its real enum name instead of "None". [A4-USMAP-CONTAINER-ENUM]</para>
/// <para>(3) Where the two writers DIFFER, and which one this follows. A top-level EnumProperty whose UEnum did
/// not read (no EnumName, no enum_underlying) is written [26][size-derived int]["None"], as Dumper-7 writes it;
/// RE-UE4SS (since 23e089e4, 2026-10) writes the bare integer instead. Both read in step: what a consumer needs at
/// the top level is the integer's width. A CONTAINER's enum inner stays [26][Byte][name-or-None] on purpose, although
/// RE-UE4SS's substitution reaches inners too: UE saves a container's enum element BY NAME
/// (FEnumProperty::SerializeItem writes an FName, NAME_None when the enum is null; an array of enums is never
/// bulk-serialized), so an integer there would misalign the reader. Point (1) is about the
/// top level; an inner's underlying stays Byte (arm 2 below). Do not align either case to RE-UE4SS. [VND9-DOC]</para>
/// </summary>
public static class UsmapExportService
{
    // USMAP magic number
    private const ushort Magic = 0x30C4;

    // EUsmapVersion, from the vendored writers: Initial=0, PackageVersioning=1, LongFName=2,
    // LargeEnums=3, ExplicitEnumValues=4 (Latest). We emit 4 -- what both canonical writers
    // produce today -- and every one of these thresholds changes the BYTES:
    //   >= PackageVersioning  : the int32 bHasVersionInfo header field becomes MANDATORY
    //   >= LongFName          : name lengths are uint16 (as this writer writes them, which is
    //                           why the version can never go below 2)
    //   >= LargeEnums         : enum member counts are uint16, so a >255-member enum survives
    //   >= ExplicitEnumValues : each enum member carries its int64 value, so an enum with gaps
    //                           or explicit values keeps them instead of being flattened to 0..N-1
    private const byte Version = 4;

    // "No UE4/UE5 version info follows." The format spells this field 'bool' and a UE bool
    // serialises as 4 bytes, so the reader consumes an int32 here either way.
    private const int NoVersionInfo = 0;

    // Fallback for an unresolved struct/enum reference. Registered up front so the write pass
    // never has to extend the name table -- see NameTable.Seal.
    private const string NoneName = "None";

    // Compression: 0 = None
    private const byte CompressionNone = 0;

    /// <summary>
    /// Property type enum matching EMappingsTypeFlags from Dumper-7/UE4SS.
    /// Byte values are a binary contract with downstream consumers (CUE4Parse / UE4SS) —
    /// they MUST match the canonical ordering in RE-UE4SS USMapGenerator/Generator.cpp and
    /// Dumper-7 Engine/Public/Unreal/Enums.h. In particular OptionalProperty=28 sits BEFORE
    /// the UE5.5+ string variants, so its slot is reserved to keep 29/30 correct.
    /// </summary>
    internal enum EPropertyType : byte
    {
        ByteProperty = 0,
        BoolProperty = 1,
        IntProperty = 2,
        FloatProperty = 3,
        ObjectProperty = 4,
        NameProperty = 5,
        DelegateProperty = 6,
        DoubleProperty = 7,
        ArrayProperty = 8,
        StructProperty = 9,
        StrProperty = 10,
        TextProperty = 11,
        InterfaceProperty = 12,
        MulticastDelegateProperty = 13,
        WeakObjectProperty = 14,
        LazyObjectProperty = 15,
        AssetObjectProperty = 16,  // pre-4.18 soft pointers, before the Soft* rename [UE4-ASSETPTR-EXPORTS]
        SoftObjectProperty = 17,
        UInt64Property = 18,
        UInt32Property = 19,
        UInt16Property = 20,
        Int64Property = 21,
        Int16Property = 22,
        Int8Property = 23,
        MapProperty = 24,
        SetProperty = 25,
        EnumProperty = 26,
        FieldPathProperty = 27,
        OptionalProperty = 28,   // UE5.2+ TOptional<T> — wraps an inner ValueProperty
        Utf8StrProperty = 29,    // UE5.5+ FUtf8String (1-byte UTF-8)
        AnsiStrProperty = 30,    // UE5.5+ FAnsiString (1-byte ANSI)
        Unknown = 0xFF,
    }

    /// <summary>[P1-ENUMNAMES] What the enum list alone does not say, or null when it says it all: UEnum::Names was not
    /// located (every enum in the .usmap is empty), or the list was cut short.</summary>
    internal static string? EnumWarning(EnumListResult r)
    {
        var parts = new List<string>(2);
        if (r.EnumNamesFailed)
            parts.Add("⚠ enum member names are unavailable on this build (UEnum::Names was not located), "
                      + "so every enum in the .usmap is empty");
        if (r.Truncated)
            parts.Add("⚠ the enum list was cut short (the scan was cancelled); re-export for a complete file");
        return parts.Count == 0 ? null : string.Join(" — ", parts);
    }

    /// <summary>[P1-ENUMNAMES] The export's enum progress line, naming what the list alone does not say.</summary>
    internal static string EnumCollectionNote(EnumListResult r)
        => EnumWarning(r) is { } w ? $"Collected {r.Enums.Count} enums — {w}" : $"Collected {r.Enums.Count} enums";

    /// <summary>
    /// Generate a complete USMAP binary file from the connected game's data.
    /// </summary>
    /// <param name="warnings">[P1-ENUMNAMES] Collects what the finished export must still say -- the enum
    /// warning, which a progress line alone loses one pipe round-trip later, and how many classes are missing. Null to ignore.</param>
    public static async Task<byte[]> GenerateUsmapAsync(
        IDumpService dump, IProgress<string>? progress = null,
        CancellationToken ct = default, ICollection<string>? warnings = null)
    {
        // 1. Collect enums
        progress?.Report("Collecting enums...");
        var enumList = await dump.ListEnumsDetailedAsync(ct);   // [P1-ENUMNAMES]
        var enums = enumList.Enums;
        progress?.Report(EnumCollectionNote(enumList));
        if (EnumWarning(enumList) is { } enumWarning) warnings?.Add(enumWarning);   // for the final status, not just progress

        // 2. Collect all Class/ScriptStruct objects
        var structTargets = new List<(string addr, string name)>();
        int offset = 0;
        const int pageSize = Constants.GObjectsWalkPageSize;
        int total = 0;

        do
        {
            ct.ThrowIfCancellationRequested();
            var page = await dump.GetObjectListAsync(offset, pageSize, ct);
            total = page.Total;

            foreach (var obj in page.Objects)
            {
                // The whole-pool exports' one predicate, which mirrors the DLL-side
                // `Aura::IsClassLikeMeta` whitelist. A bare `ClassName == "Class"` check
                // would drop every Blueprint-generated class and DynamicClass — thousands
                // of structs on a normal shipped title against a few hundred native ones,
                // and the Blueprint classes are precisely the ones a .usmap consumer needs
                // to parse saved games and network traffic. It also admits
                // UserDefinedStruct -- a Blueprint struct type, whose schema a .usmap must
                // carry like any other (Dumper-7's writer includes every UStruct that is not
                // a function) -- and skips class-default objects, which would be written as
                // empty `Default__*` structs. [USMAP-UDS-MISSING]
                if (DumpAllService.IsExportedTypeRow(obj.ClassName, obj.Name))
                    structTargets.Add((obj.Address, obj.Name));
            }

            offset += page.Scanned > 0 ? page.Scanned : page.Objects.Count;
            progress?.Report($"Scanning objects... ({offset}/{total})");
        } while (offset < total);

        progress?.Report($"Walking {structTargets.Count} classes...");

        // 3. Walk each class to get field definitions
        var classInfos = new List<ClassInfoModel>();
        int walked = 0, unreadable = 0;

        foreach (var (addr, name) in structTargets)
        {
            ct.ThrowIfCancellationRequested();
            walked++;
            if (walked % 50 == 0)
                progress?.Report($"Walking classes... ({walked}/{structTargets.Count})");

            try
            {
                var classInfo = await dump.WalkClassAsync(addr, ct);
                classInfos.Add(classInfo);
            }
            catch (Exception ex) when (!PipeLoss.EndsTheWork(ex))
            {
                unreadable++;
            }
        }
        if (unreadable > 0)
            warnings?.Add($"⚠ {unreadable:N0} of {structTargets.Count:N0} classes could not be read and are missing "
                          + "from the .usmap");

        // 4. Build binary
        progress?.Report("Writing USMAP...");
        var bytes = BuildUsmap(enums, classInfos);
        progress?.Report($"Generated USMAP ({bytes.Length} bytes, {classInfos.Count} structs, {enums.Count} enums)");
        return bytes;
    }

    /// <summary>
    /// Build the USMAP binary from pre-collected data.
    /// Exposed for testing.
    /// </summary>
    internal static byte[] BuildUsmap(
        IReadOnlyList<EnumDefinition> enums,
        IReadOnlyList<ClassInfoModel> classInfos)
    {
        var nameTable = new NameTable();

        // Pre-register all names we'll need. This pass is the ONLY place that may add to the
        // table; everything after WriteNameTable can only look up (see NameTable.Seal).
        foreach (var e in enums)
        {
            nameTable.GetOrAdd(e.Name);
            foreach (var entry in e.Entries)
                nameTable.GetOrAdd(EnumMemberName(e.Name, entry.Name));   // [USMAP-ENUM-NAME-QUALIFIED]
        }

        foreach (var ci in classInfos)
        {
            nameTable.GetOrAdd(ci.Name);
            if (!string.IsNullOrEmpty(ci.SuperName))
                nameTable.GetOrAdd(ci.SuperName);
            foreach (var f in ci.Fields)
            {
                nameTable.GetOrAdd(f.Name);
                RegisterPropertyNames(nameTable, f);
            }
        }

        // Every name the write pass can reference must exist BEFORE the table is serialised --
        // its length prefix is written once, up front. "None" is the fallback for an unresolved
        // struct/enum reference; added mid-write it would land at an index past the end of the
        // table the file had already declared.
        nameTable.GetOrAdd(NoneName);

        // Build the payload (name table + enums + structs)
        using var payload = new MemoryStream();
        using var w = new BinaryWriter(payload);

        WriteNameTable(w, nameTable);
        // The table is now fixed: a later GetOrAdd would corrupt the file rather than extend it,
        // so make that a hard error instead of a silent one.
        nameTable.Seal();
        WriteEnums(w, enums, nameTable);
        WriteStructs(w, classInfos, nameTable);

        var payloadBytes = payload.ToArray();

        // Build the final file: header + uncompressed payload
        using var final = new MemoryStream();
        using var fw = new BinaryWriter(final);

        fw.Write(Magic);                           // uint16: magic
        fw.Write(Version);                         // uint8:  version
        fw.Write(NoVersionInfo);                   // int32:  bHasVersionInfo -- REQUIRED for version >= 1
        fw.Write(CompressionNone);                 // uint8:  compression method
        fw.Write((uint)payloadBytes.Length);       // uint32: compressed size
        fw.Write((uint)payloadBytes.Length);       // uint32: decompressed size
        fw.Write(payloadBytes);
        // No CEXT extensions block -- it is optional, and Dumper-7 emits v4 without one.

        return final.ToArray();
    }

    private static void WriteNameTable(BinaryWriter w, NameTable table)
    {
        var names = table.GetOrderedNames();
        w.Write((uint)names.Length);
        foreach (var name in names)
        {
            // LongFName: uint16 length + chars (UTF-8)
            var bytes = System.Text.Encoding.UTF8.GetBytes(name);
            w.Write((ushort)bytes.Length);
            w.Write(bytes);
        }
    }

    private static void WriteEnums(BinaryWriter w, IReadOnlyList<EnumDefinition> enums, NameTable nameTable)
    {
        w.Write((uint)enums.Count);
        foreach (var e in enums)
        {
            w.Write(nameTable.IndexOf(e.Name));             // int32: name index

            // uint16 count (LargeEnums). A uint8 would both desync the stream and silently
            // truncate any enum past 255 members.
            var count = (ushort)Math.Min(e.Entries.Count, ushort.MaxValue);
            w.Write(count);                                 // uint16: member count
            for (int i = 0; i < count; i++)
            {
                w.Write(e.Entries[i].Value);                   // int64: explicit value
                w.Write(nameTable.IndexOf(EnumMemberName(e.Name, e.Entries[i].Name)));  // int32
            }
        }
    }

    /// <summary>
    /// [USMAP-ENUM-NAME-QUALIFIED] An enumerator as a consumer expects it: BARE, not
    /// <c>EnumName::Member</c>.
    ///
    /// <para>UE stores an <c>enum class</c>'s entries fully qualified, and a consumer qualifies them
    /// AGAIN, so a passed-through entry prints the name twice —
    /// <c>"EAngularDriveMode::EAngularDriveMode::TwistAndSwing"</c> where the canonical writer gives
    /// <c>"EAngularDriveMode::TwistAndSwing"</c>. Same VALUE, but nobody string-matching an enum in
    /// a CE script, a diff or a search would find it.</para>
    ///
    /// <para>⚠ The prefix is stripped ONLY when it is this enum's own name. A plain (unscoped)
    /// <c>enum</c> already arrives bare — <c>EBlendMode</c>'s entries are <c>BLEND_Opaque</c> in
    /// both writers — and must be left exactly as it is; and <c>EAngularDriveMode_MAX</c> keeps its
    /// underscore tail, because only the <c>::</c> separator is removed.</para>
    /// </summary>
    internal static string EnumMemberName(string enumName, string memberName)
    {
        if (string.IsNullOrEmpty(enumName) || string.IsNullOrEmpty(memberName)) return memberName;
        var prefix = enumName + "::";
        return memberName.StartsWith(prefix, StringComparison.Ordinal)
            ? memberName[prefix.Length..]
            : memberName;
    }

    private static void WriteStructs(BinaryWriter w, IReadOnlyList<ClassInfoModel> classInfos, NameTable nameTable)
    {
        // [USMAP-INHERITED-DUPES] A child may drop its inherited properties only if a reader can
        // actually REACH them, i.e. if its super is in this file. The struct set is every
        // Class-like/ScriptStruct object in GObjects, so a super is normally here -- but a walk
        // that threw was skipped, and dropping a child's ancestry when the ancestor is missing
        // would turn an over-reporting bug into silent data loss.
        var exported = new HashSet<string>(StringComparer.Ordinal);
        foreach (var c in classInfos)
            if (!string.IsNullOrEmpty(c.Name)) exported.Add(c.Name);
        // [LEAD-USMAP-UDS-SHADOW] A reader finds a super BY NAME, and keeps one struct per name, case-insensitively
        // (CUE4Parse: the last one wins). A super named like the struct itself, or shared by two structs, cannot be
        // reached: UE 5 names every AnimBlueprint's constant-data struct alike, and a child AnimBP's derives from its
        // parent's -- a by-name self-cycle on which CUE4Parse's super walk never ends.
        var nameCounts = new Dictionary<string, int>(StringComparer.OrdinalIgnoreCase);
        foreach (var c in classInfos)
            if (!string.IsNullOrEmpty(c.Name)) nameCounts[c.Name] = nameCounts.GetValueOrDefault(c.Name) + 1;

        w.Write((uint)classInfos.Count);
        foreach (var ci in classInfos)
        {
            w.Write(nameTable.IndexOf(ci.Name));            // int32: struct name index

            // Super struct index: -1 if none, and for a super no reader can reach by its name, which keeps the
            // whole chain below exactly as for a super missing from the file.
            bool superAmbiguous = !string.IsNullOrEmpty(ci.SuperName)
                                  && (string.Equals(ci.SuperName, ci.Name, StringComparison.OrdinalIgnoreCase)
                                      || nameCounts.GetValueOrDefault(ci.SuperName) > 1);
            bool superReachable = !superAmbiguous
                                  && !string.IsNullOrEmpty(ci.SuperName)
                                  && nameTable.Contains(ci.SuperName)
                                  && exported.Contains(ci.SuperName);
            if (!superAmbiguous && !string.IsNullOrEmpty(ci.SuperName) && nameTable.Contains(ci.SuperName))
                w.Write(nameTable.IndexOf(ci.SuperName));
            else
                w.Write(-1);                                // int32: super index (-1 = none)

            // [USMAP-INHERITED-DUPES] Order is not the writer's to invent, and it is not the
            // DLL's to be trusted with either: `Ubel.cpp` sorts its field list with a NON-stable
            // std::sort on Offset alone, and packed bitfield bools all share one Offset, so their
            // arrival order is arbitrary between runs. The engine's schema order is PropertyLink
            // order -- declaration order -- which for a packed byte is ascending bit position, so
            // ties break on the field mask. Same ordering the SDK emitter already uses.
            var ordered = ci.Fields.OrderBy(f => f.Offset).ThenBy(f => f.BoolFieldMask).ToList();

            // [USMAP-INHERITED-DUPES] The DLL prepends the ENTIRE SuperStruct chain; emitting all of
            // it AND the super pointer would repeat every child's ancestry and shift every
            // own-property schema index by the size of it. A consumer decodes an unversioned cooked
            // object BY SCHEMA INDEX over the chain, so it would land on a different property.
            // Core/PropertyOwnership holds the boundary rule, shared with the SDK header emitter so
            // there is one copy of it.
            var fields = ordered;
            if (superReachable)
            {
                int ownStart = PropertyOwnership.OwnStartOffset(
                    ci.SuperName, ci.SuperPropertiesSize, ci.OwnPropertiesStart,
                    ordered.Count > 0 ? ordered[0].Offset : null);
                fields = ordered.Where(f => f.Offset >= ownStart).ToList();
            }

            // These two counts are NOT the same number. The first is the sum of every property's
            // ArrayDim -- a static array Foo[4] occupies four schema slots -- and the second is
            // how many property RECORDS follow. Writing Fields.Count for both makes a reader that
            // walks schema slots disagree with the records it is actually handed.
            int totalSlots = 0;
            foreach (var f in fields) totalSlots += ArrayDimOf(f);

            w.Write((ushort)Math.Min(totalSlots, ushort.MaxValue));       // uint16: schema slot count
            w.Write((ushort)Math.Min(fields.Count, ushort.MaxValue));     // uint16: record count

            int slot = 0;
            foreach (var f in fields)
            {
                var dim = ArrayDimOf(f);
                w.Write((ushort)Math.Min(slot, ushort.MaxValue)); // uint16: this property's schema index
                w.Write((byte)dim);                         // uint8:  array dim. ONE byte, and the real
                                                            //         value: a hardcoded 2-byte 0 slid the
                                                            //         stream AND told the reader to
                                                            //         register no slots at all.
                w.Write(nameTable.IndexOf(f.Name));         // int32:  property name index
                WritePropertyType(w, f, nameTable);         // recursive property type
                slot += dim;
            }
        }
    }

    /// <summary>
    /// Write the recursive property type descriptor for a field.
    /// </summary>
    internal static void WritePropertyType(BinaryWriter w, FieldInfoModel f, NameTable nameTable)
    {
        // [A4-USMAP-ENUM-UNDERLYING] arm 3: a ByteProperty carrying an enum (TEnumAsByte) takes the canonical
        // fake shape [26][0][enumName], as both vendored writers emit. A bare ByteProperty made every consumer
        // show its number instead of its name.
        if (f.TypeName == "ByteProperty" && !string.IsNullOrEmpty(f.EnumName))
        {
            w.Write((byte)EPropertyType.EnumProperty);
            w.Write((byte)EPropertyType.ByteProperty);
            w.Write(nameTable.IndexOf(f.EnumName));
            return;
        }

        var propType = MapPropertyType(f.TypeName);
        w.Write((byte)propType);

        switch (propType)
        {
            case EPropertyType.EnumProperty:
                // EnumProperty: underlying type + enum name. [A4-USMAP-ENUM-UNDERLYING] arm 1: the underlying
                // type is the enum's REAL width -- unversioned cooked data serializes an enum UPROPERTY as an
                // integer of its own size, and CUE4Parse takes that size from here. A hardcoded Byte would make a
                // `: uint32` enum read 1 byte of 4 and misalign every later property of its object.
                WriteInnerPropertyType(w, EnumUnderlyingTypeFor(f.EnumUnderlyingType, f.Size));
                w.Write(nameTable.IndexOf(
                    !string.IsNullOrEmpty(f.EnumName) ? f.EnumName : "None"));
                break;

            case EPropertyType.StructProperty:
                w.Write(nameTable.IndexOf(
                    !string.IsNullOrEmpty(f.StructType) ? f.StructType : "None"));
                break;

            case EPropertyType.ArrayProperty:
                WriteInnerPropertyTypeFromField(w, f.InnerType, f.InnerStructType,
                    f.InnerEnumName, f.InnerOf, nameTable);
                break;

            case EPropertyType.SetProperty:
                WriteInnerPropertyTypeFromField(w, f.ElemType, f.ElemStructType,
                    f.ElemEnumName, f.ElemOf, nameTable);
                break;

            case EPropertyType.MapProperty:
                WriteInnerPropertyTypeFromField(w, f.KeyType, f.KeyStructType,
                    f.KeyEnumName, f.KeyOf, nameTable);
                WriteInnerPropertyTypeFromField(w, f.ValueType, f.ValueStructType,
                    f.ValueEnumName, f.ValueOf, nameTable);
                break;

            case EPropertyType.OptionalProperty:
                // TOptional<T>: write the wrapped value type recursively (mirrors UE4SS
                // FOptionalProperty / CUE4Parse). The DLL fills the Inner* metadata for OptionalProperty
                // exactly as it does for ArrayProperty.
                WriteInnerPropertyTypeFromField(w, f.InnerType, f.InnerStructType,
                    f.InnerEnumName, f.InnerOf, nameTable);
                break;

            // Simple types: no extra data needed
            default:
                break;
        }
    }

    private static void WriteInnerPropertyType(BinaryWriter w, string innerTypeName)
    {
        w.Write((byte)MapPropertyType(innerTypeName));
    }

    /// <summary>[USMAP-ENUM-SIGNEDNESS] An EnumProperty's underlying integer type: the UnderlyingProp type the DLL
    /// read (<c>enum_underlying</c>), which carries the signedness, when its width agrees with the field's size.
    /// The width is what a consumer deserializes, and the size is measured on every field, so a type name read
    /// through one pointer that disagrees with it -- or none, from an older DLL -- gives way to the size.</summary>
    internal static string EnumUnderlyingTypeFor(string underlyingType, int size) =>
        IntegerWidthOf(underlyingType) is int width && width == size ? underlyingType : EnumUnderlyingTypeFor(size);

    /// <summary>[A4-USMAP-ENUM-UNDERLYING] An EnumProperty's underlying integer type, from its element size:
    /// 1 / 2 / 4 / 8 -> Byte / UInt16 / Int / Int64. That is the width a consumer deserializes, never the
    /// signedness. Anything else is Byte -- never the unmapped 0xFF, which no reader can skip.</summary>
    internal static string EnumUnderlyingTypeFor(int size) => size switch
    {
        2 => "UInt16Property",
        4 => "IntProperty",
        8 => "Int64Property",
        _ => "ByteProperty",
    };

    private static int? IntegerWidthOf(string typeName) => typeName switch
    {
        "ByteProperty" or "Int8Property" => 1,
        "Int16Property" or "UInt16Property" => 2,
        "IntProperty" or "UInt32Property" => 4,
        "Int64Property" or "UInt64Property" => 8,
        _ => null,
    };

    private static void WriteInnerPropertyTypeFromField(
        BinaryWriter w, string innerType, string structType,
        string enumName, FieldInfoModel? described, NameTable nameTable)
    {
        // [USMAP-NESTED-CONTAINER-2026-12-30] A container inside a container has a type of its own after it, and an enum
        // wider than a byte its real width: the DLL sends both as a field of their own.
        if (described is not null)
        {
            WritePropertyType(w, described, nameTable);
            return;
        }

        // [A4-USMAP-CONTAINER-ENUM] Arm 3 for an INNER: a TEnumAsByte inner takes the canonical [26][0][enumName], as
        // both vendored writers emit (Dumper-7 recurses into the inner; RE-UE4SS maps it to EnumProperty). UE 5.8
        // serializes each element of such an array BY NAME, so a bare [0] misaligned every consumer.
        if (innerType == "ByteProperty" && !string.IsNullOrEmpty(enumName))
        {
            w.Write((byte)EPropertyType.EnumProperty);
            w.Write((byte)EPropertyType.ByteProperty);
            w.Write(nameTable.IndexOf(enumName));
            return;
        }

        var propType = MapPropertyType(innerType);
        w.Write((byte)propType);

        switch (propType)
        {
            case EPropertyType.StructProperty:
                w.Write(nameTable.IndexOf(
                    !string.IsNullOrEmpty(structType) ? structType : "None"));
                break;

            case EPropertyType.EnumProperty:
                // Arm 2 of [A4-USMAP-ENUM-UNDERLYING]: a byte, as a wider one comes described (above). The enum NAME is the inner's own ([A4-USMAP-CONTAINER-ENUM]), "None" when it has none.
                WriteInnerPropertyType(w, "ByteProperty");
                w.Write(nameTable.IndexOf(
                    !string.IsNullOrEmpty(enumName) ? enumName : "None"));
                break;

            // A container the DLL did not describe (an older one): a reader takes the type of what it holds next, so one
            // must be there, or every record after this one is read from the wrong place.
            case EPropertyType.ArrayProperty:
            case EPropertyType.SetProperty:
            case EPropertyType.OptionalProperty:
                WriteInnerPropertyType(w, "ByteProperty");
                break;

            case EPropertyType.MapProperty:
                WriteInnerPropertyType(w, "ByteProperty");
                WriteInnerPropertyType(w, "ByteProperty");
                break;
        }
    }

    internal static EPropertyType MapPropertyType(string typeName)
    {
        return typeName switch
        {
            "ByteProperty" => EPropertyType.ByteProperty,
            "BoolProperty" => EPropertyType.BoolProperty,
            "IntProperty" => EPropertyType.IntProperty,
            "FloatProperty" => EPropertyType.FloatProperty,
            "ObjectProperty" => EPropertyType.ObjectProperty,
            "ClassProperty" => EPropertyType.ObjectProperty,
            "NameProperty" => EPropertyType.NameProperty,
            "DelegateProperty" => EPropertyType.DelegateProperty,
            "DoubleProperty" => EPropertyType.DoubleProperty,
            "ArrayProperty" => EPropertyType.ArrayProperty,
            "StructProperty" => EPropertyType.StructProperty,
            "StrProperty" => EPropertyType.StrProperty,
            "TextProperty" => EPropertyType.TextProperty,
            "InterfaceProperty" => EPropertyType.InterfaceProperty,
            "MulticastDelegateProperty" => EPropertyType.MulticastDelegateProperty,
            "MulticastInlineDelegateProperty" => EPropertyType.MulticastDelegateProperty,
            "MulticastSparseDelegateProperty" => EPropertyType.MulticastDelegateProperty,
            "WeakObjectProperty" => EPropertyType.WeakObjectProperty,
            "LazyObjectProperty" => EPropertyType.LazyObjectProperty,
            "SoftObjectProperty" => EPropertyType.SoftObjectProperty,
            "SoftClassProperty" => EPropertyType.SoftObjectProperty,
            // [UE4-ASSETPTR-EXPORTS] 4.11-4.17's soft pointers, before 4.18 renamed them: the slot the format keeps for
            // them, the class flavour with it as SoftClass goes with SoftObject.
            "AssetObjectProperty" => EPropertyType.AssetObjectProperty,
            "AssetClassProperty" => EPropertyType.AssetObjectProperty,
            "UInt64Property" => EPropertyType.UInt64Property,
            "UInt32Property" => EPropertyType.UInt32Property,
            "UInt16Property" => EPropertyType.UInt16Property,
            "Int64Property" => EPropertyType.Int64Property,
            "Int16Property" => EPropertyType.Int16Property,
            "Int8Property" => EPropertyType.Int8Property,
            "MapProperty" => EPropertyType.MapProperty,
            "SetProperty" => EPropertyType.SetProperty,
            "EnumProperty" => EPropertyType.EnumProperty,
            "FieldPathProperty" => EPropertyType.FieldPathProperty,
            // UE5.5+ string variants — pure scalar, no extra type bytes (like StrProperty).
            "Utf8StrProperty" => EPropertyType.Utf8StrProperty,
            "AnsiStrProperty" => EPropertyType.AnsiStrProperty,
            // UE5.2+ TOptional<T> — WritePropertyType recurses into the wrapped value type.
            "OptionalProperty" => EPropertyType.OptionalProperty,
            _ => EPropertyType.Unknown,
        };
    }

    /// <summary>
    /// Static C-array dimension of a property (Foo[4] -> 4), floored at 1. A property always
    /// occupies at least one schema slot, and a 0 here tells a reader to register none.
    /// </summary>
    private static int ArrayDimOf(FieldInfoModel f) => f.ArrayDim > 0 ? f.ArrayDim : 1;

    private static void RegisterPropertyNames(NameTable table, FieldInfoModel f)
    {
        if (!string.IsNullOrEmpty(f.StructType)) table.GetOrAdd(f.StructType);
        if (!string.IsNullOrEmpty(f.EnumName)) table.GetOrAdd(f.EnumName);
        // [A4-USMAP-CONTAINER-ENUM] every container inner's own enum, or IndexOf would find no entry for it
        if (!string.IsNullOrEmpty(f.InnerEnumName)) table.GetOrAdd(f.InnerEnumName);
        if (!string.IsNullOrEmpty(f.ElemEnumName)) table.GetOrAdd(f.ElemEnumName);
        if (!string.IsNullOrEmpty(f.KeyEnumName)) table.GetOrAdd(f.KeyEnumName);
        if (!string.IsNullOrEmpty(f.ValueEnumName)) table.GetOrAdd(f.ValueEnumName);
        if (!string.IsNullOrEmpty(f.InnerStructType)) table.GetOrAdd(f.InnerStructType);
        if (!string.IsNullOrEmpty(f.ElemStructType)) table.GetOrAdd(f.ElemStructType);
        if (!string.IsNullOrEmpty(f.KeyStructType)) table.GetOrAdd(f.KeyStructType);
        if (!string.IsNullOrEmpty(f.ValueStructType)) table.GetOrAdd(f.ValueStructType);
        foreach (var inner in new[] { f.InnerOf, f.ElemOf, f.KeyOf, f.ValueOf })
            if (inner is not null) RegisterPropertyNames(table, inner);
    }

    /// <summary>
    /// Name table: maps strings to sequential integer indices.
    /// </summary>
    internal sealed class NameTable
    {
        private readonly Dictionary<string, int> _map = new();
        private readonly List<string> _ordered = new();

        private bool _sealed;

        public int GetOrAdd(string name)
        {
            if (_map.TryGetValue(name, out var idx))
                return idx;
            if (_sealed)
            {
                // Appending here would hand out an index past the end of the table already
                // written to the file, which is a silently corrupt export. Fail loudly instead.
                throw new InvalidOperationException(
                    $"USMAP name table is sealed; '{name}' was not registered before serialization.");
            }
            idx = _ordered.Count;
            _map[name] = idx;
            _ordered.Add(name);
            return idx;
        }

        /// <summary>
        /// Freeze the table. Called once the name block has been written; from then on the set of
        /// valid indices is fixed by the file itself.
        /// </summary>
        public void Seal() => _sealed = true;

        /// <summary>
        /// Index of an already-registered name, or the index of "None" for anything unregistered.
        /// Never appends — this is the only lookup the write pass may use.
        /// </summary>
        public int IndexOf(string name)
        {
            if (_map.TryGetValue(name, out var idx)) return idx;
            return _map.TryGetValue(NoneName, out var none) ? none : 0;
        }

        public bool Contains(string name) => _map.ContainsKey(name);

        public string[] GetOrderedNames() => _ordered.ToArray();

        public int Count => _ordered.Count;
    }
}
