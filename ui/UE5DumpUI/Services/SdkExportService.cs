using System.Text;
using UE5DumpUI.Core;
using UE5DumpUI.Models;

namespace UE5DumpUI.Services;

/// <summary>
/// Generates C++ SDK offset headers from UClass/UStruct definitions.
/// Supports both LiveFieldValue (single-class from LiveWalker) and
/// ClassInfoModel (bulk from walk_class / static schema).
/// </summary>
public static class SdkExportService
{
    /// <summary>
    /// Generate a C++ header for a single class from LiveWalker field values.
    /// </summary>
    /// <param name="superPropsSize">
    /// The super's PropertiesSize — where this class's own properties begin. Callers that have
    /// walked the class should pass <c>ClassInfoModel.SuperPropertiesSize</c>; 0 falls back to the
    /// first-field heuristic. Without it every inherited property is re-declared inside a struct
    /// that already inherits it.
    /// </param>
    public static string GenerateClassHeader(
        string className, string superName, int propsSize,
        IReadOnlyList<LiveFieldValue> fields, string? fullPath = null, int superPropsSize = 0,
        int ownPropsStart = -1)
    {
        var sb = new StringBuilder(fields.Count * 80 + 256);
        EmitFileHeader(sb);
        EmitClassHeaderFromLive(sb, className, superName, propsSize, fields, fullPath, superPropsSize,
                                ownPropsStart);
        return sb.ToString();
    }

    /// <summary>
    /// Generate a C++ header for a single class from static schema (ClassInfoModel).
    /// </summary>
    public static string GenerateClassHeaderFromSchema(ClassInfoModel classInfo)
    {
        var sb = new StringBuilder(classInfo.Fields.Count * 80 + 256);
        EmitFileHeader(sb);
        EmitClassHeaderFromSchema(sb, classInfo, SdkTypeNames.Single(classInfo.Name, classInfo.FullPath, classInfo.SuperName), 0);
        return sb.ToString();
    }

    /// <summary>
    /// Default chunk size for the batched walk_class fan-out. Exposed
    /// internally so tests can hit the chunk-boundary edge cases at
    /// (chunkSize - 1) / chunkSize / (chunkSize + 1) class counts.
    /// </summary>
    internal const int FullSdkBatchChunkSize = 200;

    /// <summary>
    /// Bulk: generate headers for multiple classes (one big file).
    ///
    /// Walks classes in batches of <see cref="FullSdkBatchChunkSize"/>
    /// via <c>walk_class_batch</c> to collapse N pipe round-trips into
    /// N / chunkSize. The batch DLL command is a trivial loop over the
    /// same <c>Ubel::WalkClassEx</c> function the single-call path
    /// uses, so each batch element is byte-identical to a single
    /// <see cref="IDumpService.WalkClassAsync"/> response — output of
    /// this method is unchanged from the pre-batch implementation for
    /// any given input. If a batch call throws or returns the wrong
    /// number of results, the chunk is retried as N single calls so
    /// per-class error attribution (the <c>// ERROR: ...</c> line) is
    /// preserved.
    /// </summary>
    public static async Task<string> GenerateFullSdkAsync(
        IDumpService dump, IProgress<string>? progress = null,
        CancellationToken ct = default)
    {
        // 1. Collect all Class/ScriptStruct objects
        var targets = new List<(string addr, string name, string className)>();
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
                // Mirrors the DLL-side `Aura::IsClassLikeMeta` whitelist
                // (Class + BPGC variants + DynamicClass). A bare
                // `ClassName == "Class"` check silently drops every
                // BlueprintGeneratedClass — which is where most
                // game-specific cheat targets live.
                // [SDK-UDS-MISSING] A Blueprint UserDefinedStruct is its own UScriptStruct subclass, so its
                // row reads "UserDefinedStruct": without it, every Blueprint member of that type would name
                // a struct the header never defined.
                // Shared with the USMAP collector: class-like metas, native and user-defined
                // structs, never a class-default object (which would come out as an empty
                // `struct Default__X {}`).
                if (DumpAllService.IsExportedTypeRow(obj.ClassName, obj.Name))
                    targets.Add((obj.Address, obj.Name, obj.ClassName));
            }

            offset += page.Scanned > 0 ? page.Scanned : page.Objects.Count;
            progress?.Report($"Scanning objects... ({offset}/{total})");
        } while (offset < total);

        progress?.Report($"Walking {targets.Count} classes...");

        // 2. Walk each class to get field definitions, batched. Nothing is emitted yet: a type's C++
        // name depends on every other type of the same name [SDK-TYPE-NAMES], so the whole pool is
        // walked before the first struct is written.
        var walks = new ClassInfoModel?[targets.Count];

        int walked = 0;
        for (int chunkStart = 0; chunkStart < targets.Count; chunkStart += FullSdkBatchChunkSize)
        {
            ct.ThrowIfCancellationRequested();
            int chunkEnd = Math.Min(chunkStart + FullSdkBatchChunkSize, targets.Count);
            int chunkLen = chunkEnd - chunkStart;
            var chunkAddrs = new string[chunkLen];
            for (int i = 0; i < chunkLen; i++)
                chunkAddrs[i] = targets[chunkStart + i].addr;

            // Try the batched path first. We treat any failure (pipe
            // exception, unexpected element count) as a hint that the
            // chunk must be retried single-call to preserve per-class
            // error attribution. Cancellations always propagate.
            List<ClassInfoModel>? batchResult = null;
            try
            {
                var fetched = await dump.WalkClassesBatchAsync(chunkAddrs, ct);
                if (fetched.Count == chunkLen)
                    batchResult = fetched;
            }
            catch (Exception ex) when (PipeLoss.EndsTheWork(ex))
            {
                throw;
            }
            catch
            {
                // batchResult stays null → fallback below.
            }

            if (batchResult != null)
            {
                for (int i = 0; i < chunkLen; i++)
                {
                    walks[chunkStart + i] = batchResult[i];
                    walked++;
                    if (walked % 50 == 0)
                        progress?.Report($"Walking classes... ({walked}/{targets.Count})");
                }
            }
            else
            {
                // Per-class fallback — same shape as the pre-batch path.
                for (int i = 0; i < chunkLen; i++)
                {
                    ct.ThrowIfCancellationRequested();
                    var (addr, _, _) = targets[chunkStart + i];
                    try
                    {
                        walks[chunkStart + i] = await dump.WalkClassAsync(addr, ct);
                    }
                    catch (Exception ex) when (PipeLoss.EndsTheWork(ex))
                    {
                        throw;
                    }
                    catch
                    {
                        // walks[i] stays null: emitted below as the per-class error line.
                    }
                    walked++;
                    if (walked % 50 == 0)
                        progress?.Report($"Walking classes... ({walked}/{targets.Count})");
                }
            }
        }

        // A class the DLL refuses comes back as an EMPTY ClassInfo (Ubel::WalkClassEx), not an error.
        // Emitted, it would be a real-looking `struct X {}` of size 0 that every derived class sits
        // on; it gets the failed walk's ERROR line instead, and keeps its GObjects name for them.
        var refused = new bool[targets.Count];
        for (int i = 0; i < targets.Count; i++)
        {
            if (walks[i] is { } w && string.IsNullOrEmpty(w.Name))
            {
                walks[i] = null;
                refused[i] = true;
            }
        }

        // 3. Name every type once, against the whole pool, then emit in GObjects order.
        var entries = new SdkTypeNames.Entry[targets.Count];
        for (int i = 0; i < targets.Count; i++)
        {
            var (addr, name, meta) = targets[i];
            var info = walks[i];
            entries[i] = new SdkTypeNames.Entry(
                addr, info?.Name ?? name, !DumpAllService.IsStructMetaName(meta), info?.FullPath ?? "", info?.PropertiesSize ?? 0);
        }
        // A super the pool does not hold is a type the user must supply under its own name, so no
        // pool type may take that spelling (a pool type named like its missing super would otherwise
        // come out inheriting from itself).
        var addresses = new HashSet<string>(targets.Select(t => t.addr), StringComparer.Ordinal);
        var rawNames = new HashSet<string>(entries.Select(e => e.Name), StringComparer.Ordinal);
        var outside = walks.Where(w => w is not null && !string.IsNullOrEmpty(w.SuperName)
                                       && (string.IsNullOrEmpty(w.SuperAddress)
                                               ? !rawNames.Contains(w.SuperName)
                                               : !addresses.Contains(w.SuperAddress)))
                           .Select(w => w!.SuperName);
        var names = new SdkTypeNames(entries, outside);

        var sb = new StringBuilder(targets.Count * 512);
        EmitFileHeader(sb);
        sb.AppendLine("#pragma once");
        sb.AppendLine("#include <cstdint>");
        sb.AppendLine();
        for (int i = 0; i < targets.Count; i++)
        {
            if (walks[i] is { } info)
                EmitClassHeaderFromSchema(sb, info, names, i);
            else if (refused[i])
                sb.AppendLine($"// ERROR: Failed to walk {targets[i].name} at {targets[i].addr} (the DLL returned an empty class)");
            else
                sb.AppendLine($"// ERROR: Failed to walk {targets[i].name} at {targets[i].addr}");
            sb.AppendLine();
        }

        progress?.Report($"Generated SDK with {walked} classes");
        return sb.ToString();
    }

    // --- Type Mapping ---

    /// <summary>
    /// One C++ member declaration, split into the two halves a declarator actually has:
    /// <see cref="Type"/> goes <b>before</b> the identifier and <see cref="ArraySuffix"/>
    /// (<c>""</c>, or <c>"[0xN]"</c>) goes <b>after</b> it.
    ///
    /// <para>They are separate because C++ has no <c>uint8_t[0x40] CellBounds;</c> form: an extent
    /// baked into the type string and written as <c>{type} {name};</c> is a syntax error, and one is
    /// enough to stop the whole header compiling. The raw-byte fallbacks (every
    /// <c>OptionalProperty</c> and every unresolved <c>StructProperty</c>) carry an extent, so they
    /// need the split as much as the padding emitter does.</para>
    /// </summary>
    internal readonly record struct CppDecl(string Type, string ArraySuffix);

    /// <summary>
    /// Map a UE property to its C++ declaration, using FieldInfoModel metadata.
    /// </summary>
    /// <param name="names">The pool the header's types are named against; none means a reference is
    /// only sanitised [SDK-TYPE-NAMES].</param>
    /// <param name="fromPath">The referring type's path: picks the nearest of several same-named holders.</param>
    internal static CppDecl MapCppDecl(FieldInfoModel field, SdkTypeNames? names = null, string? fromPath = null)
    {
        var t = names ?? SdkTypeNames.None;
        string S(string n, int size = 0) => t.Reference(n, SdkTypeNames.Kind.Struct, fromPath, size);
        string C(string n) => t.Reference(n, SdkTypeNames.Kind.Class, fromPath);
        string E(string n) => t.Reference(n, SdkTypeNames.Kind.Enum, fromPath);
        return MapCppDeclCore(
            field.TypeName, S(field.StructType, field.Size), C(field.ObjClassName),
            field.InnerType, S(field.InnerStructType), C(field.InnerObjClass),
            field.KeyType, S(field.KeyStructType), field.ValueType, S(field.ValueStructType),
            field.ElemType, S(field.ElemStructType), E(field.EnumName),
            field.BoolFieldMask, field.Size,
            ClassValuedCpp(field.TypeName, field.ObjClassName, field.MetaClassName, C),
            ClassValuedCpp(field.InnerType, field.InnerObjClass, field.InnerMetaClass, C) ?? ContainedEnumCpp(field.InnerType, field.InnerEnumName, field.InnerOf, E),
            ClassValuedCpp(field.KeyType, field.KeyObjClass, field.KeyMetaClass, C) ?? ContainedEnumCpp(field.KeyType, field.KeyEnumName, field.KeyOf, E),
            ClassValuedCpp(field.ValueType, field.ValueObjClass, field.ValueMetaClass, C) ?? ContainedEnumCpp(field.ValueType, field.ValueEnumName, field.ValueOf, E),
            ClassValuedCpp(field.ElemType, field.ElemObjClass, field.ElemMetaClass, C) ?? ContainedEnumCpp(field.ElemType, field.ElemEnumName, field.ElemOf, E),
            C(field.KeyObjClass), C(field.ValueObjClass), C(field.ElemObjClass));
    }

    /// <summary>
    /// Map a UE property to its C++ declaration, using LiveFieldValue metadata.
    /// <para>[SDK-LIVE-VALUE-TYPES] A live row describes what the instance HOLDS: its
    /// <c>EnumName</c> is the enum VALUE's name and its <c>PtrClassName</c> the pointee's RUNTIME
    /// class. Neither is a type, so neither is used as one: an enum is an integer of its size and a
    /// pointee is UObject. The struct names a live row carries are read from the declared property
    /// and stay. Live Walker exports from <c>walk_class</c> whenever it can; this is its fallback.</para>
    /// </summary>
    internal static CppDecl MapCppDecl(LiveFieldValue field, SdkTypeNames? names = null, string? fromPath = null)
    {
        var t = names ?? SdkTypeNames.None;
        string S(string n, int size = 0) => t.Reference(n, SdkTypeNames.Kind.Struct, fromPath, size);
        field = field.FixedElements?.FirstOrDefault() ?? field;   // a fixed array's row has the type alone
        return MapCppDeclCore(
            field.TypeName, S(field.StructTypeName, field.Size), "",
            field.ArrayInnerType, S(field.ArrayStructType), "",
            field.MapKeyType, S(field.MapKeyStructType), field.MapValueType, S(field.MapValueStructType),
            field.SetElemType, S(field.SetElemStructType), "",
            field.BoolFieldMask, field.Size);
    }

    /// <summary>
    /// [SDK-METACLASS] The C++ of a class-valued property, or null for any other type. <c>obj_class</c>
    /// is its PropertyClass: <c>Class</c> for a TSubclassOf -- but UHT also turns
    /// <c>TObjectPtr&lt;UBlueprintGeneratedClass&gt;</c> / <c>TObjectPtr&lt;UVerseClass&gt;</c> into a
    /// ClassProperty whose PropertyClass is that class and whose MetaClass is Object, which is a pointer
    /// to it, not a TSubclassOf of it. <c>meta_class</c> is the class a TSubclassOf / TSoftClassPtr holds
    /// a subclass of; Object means any class, and an older DLL sends none. The decision is taken on the
    /// UE names; <paramref name="resolve"/> spells them for the header.
    /// </summary>
    private static string? ClassValuedCpp(string propertyType, string propertyClass, string metaClass,
                                          Func<string, string> resolve)
    {
        bool knownMeta = !string.IsNullOrEmpty(metaClass) && metaClass != "Object";
        return propertyType switch
        {
            "ClassProperty" when !string.IsNullOrEmpty(propertyClass) && propertyClass != "Class"
                => $"class {resolve(propertyClass)}*",
            "ClassProperty" => knownMeta ? $"TSubclassOf<class {resolve(metaClass)}>" : "UClass*",
            "SoftClassProperty" => knownMeta ? $"TSoftClassPtr<class {resolve(metaClass)}>" : "TSoftClassPtr<UObject>",
            // [UE4-ASSETPTR-EXPORTS] TSoftClassPtr's name before 4.18 (UE_4.10's AssetPtr.h).
            "AssetClassProperty" => knownMeta ? $"TAssetSubclassOf<class {resolve(metaClass)}>" : "TAssetSubclassOf<UObject>",
            _ => null,
        };
    }

    /// <summary>
    /// [SDK-CONTAINER-ENUM-2026-12-30] The C++ of an enum a container holds, or null for any other type: its name, else an
    /// integer of its own size, as the scalar path has it. The DLL describes one wider than a byte (<paramref name="of"/>);
    /// one it says nothing of is a byte.
    /// </summary>
    private static string? ContainedEnumCpp(string type, string enumName, FieldInfoModel? of, Func<string, string> resolve) =>
        type is not ("EnumProperty" or "ByteProperty") ? null
        : !string.IsNullOrEmpty(enumName) ? resolve(enumName)
        : type == "EnumProperty" && of is not null ? UnsignedOfSize(of.Size)
        : null;

    /// <summary>An unsigned integer of the given byte size, or null for a size no integer has.</summary>
    private static string? UnsignedOfSize(int size) => size switch
    {
        1 => "uint8_t",
        2 => "uint16_t",
        4 => "uint32_t",
        8 => "uint64_t",
        _ => null,
    };

    /// <summary>
    /// The raw-byte fallback: a property we have no C++ spelling for is declared as a byte array
    /// of its measured size. One place, deliberately — an unresolved <c>StructProperty</c> and an
    /// unknown property type are the same situation, and two copies of this could disagree.
    /// </summary>
    private static CppDecl RawBytes(int size)
    {
        // A zero/negative size cannot be an array at all (MSVC rejects `x[0]` with C2466), so it
        // degrades to a single byte. Emitting `[0x0]` would reproduce the very failure this
        // function exists to prevent: a header that does not compile.
        int extent = size > 0 ? size : 1;
        return new CppDecl("uint8_t", $"[0x{extent:X}]");
    }

    private static CppDecl MapCppDeclCore(
        string typeName, string structType, string objClassName,
        string innerType, string innerStructType, string innerObjClass,
        string keyType, string keyStructType, string valueType, string valueStructType,
        string elemType, string elemStructType, string enumName,
        int boolFieldMask, int size,
        string? classCpp = null, string? innerClassCpp = null, string? keyClassCpp = null,
        string? valueClassCpp = null, string? elemClassCpp = null,
        string keyObjClass = "", string valueObjClass = "", string elemObjClass = "")
    {
        // `null` means "no C++ spelling for this" and is the ONLY route to the raw-byte fallback,
        // so the extent can never be smuggled into a type string again.
        string? cppType = typeName switch
        {
            "IntProperty" => "int32_t",
            "Int8Property" => "int8_t",
            "Int16Property" => "int16_t",
            "Int64Property" => "int64_t",
            "UInt16Property" => "uint16_t",
            "UInt32Property" => "uint32_t",
            "UInt64Property" => "uint64_t",
            "FloatProperty" => "float",
            "DoubleProperty" => "double",
            "BoolProperty" => "bool",
            "NameProperty" => "FName",
            "StrProperty" => "FString",
            // UE5.5+ split FString into 1-byte string variants (TArray<char>):
            // FUtf8String (UTF-8) and FAnsiString (ANSI). Distinct UE types, not FString aliases.
            "Utf8StrProperty" => "FUtf8String",
            "AnsiStrProperty" => "FAnsiString",
            "TextProperty" => "FText",

            "ObjectProperty" => FormatPtrType("class", objClassName, "UObject"),
            // [SDK-METACLASS] decided by ClassValuedCpp; a live row carries no MetaClass.
            "ClassProperty" => classCpp ?? "UClass*",
            "WeakObjectProperty" => !string.IsNullOrEmpty(objClassName)
                ? $"TWeakObjectPtr<class {objClassName}>"
                : "TWeakObjectPtr<UObject>",
            "SoftObjectProperty" => !string.IsNullOrEmpty(objClassName)
                ? $"TSoftObjectPtr<class {objClassName}>"
                : "TSoftObjectPtr<UObject>",
            "SoftClassProperty" => classCpp ?? "TSoftClassPtr<UObject>",
            // [UE4-ASSETPTR-EXPORTS] 4.11-4.17's soft pointers, by their own names: 4.18 renamed them (and kept these
            // as deprecated aliases), so a header for such a title reads as its engine headers do.
            "AssetObjectProperty" => !string.IsNullOrEmpty(objClassName)
                ? $"TAssetPtr<class {objClassName}>"
                : "TAssetPtr<UObject>",
            "AssetClassProperty" => classCpp ?? "TAssetSubclassOf<UObject>",
            "InterfaceProperty" => !string.IsNullOrEmpty(objClassName)
                ? $"TScriptInterface<class {objClassName}>"
                : "TScriptInterface<IInterface>",
            "LazyObjectProperty" => !string.IsNullOrEmpty(objClassName)
                ? $"TLazyObjectPtr<class {objClassName}>"
                : "TLazyObjectPtr<UObject>",

            "StructProperty" => !string.IsNullOrEmpty(structType)
                ? $"struct {structType}"
                : null,   // unresolved struct → raw bytes, extent AFTER the identifier

            "ArrayProperty" => $"TArray<{MapInnerCppType(innerType, innerStructType, innerObjClass, innerClassCpp)}>",
            // [SDK-CONTAINER-OBJCLASS] a key / value / element of the object family names its class, as an Array inner does
            "MapProperty" => $"TMap<{MapInnerCppType(keyType, keyStructType, keyObjClass, keyClassCpp)}, {MapInnerCppType(valueType, valueStructType, valueObjClass, valueClassCpp)}>",
            "SetProperty" => $"TSet<{MapInnerCppType(elemType, elemStructType, elemObjClass, elemClassCpp)}>",

            // With no known enum type, an integer of the property's own size: a 4-byte enum declared
            // uint8_t shifts every member after it, because the padding pass trusts the row's Size.
            "EnumProperty" => !string.IsNullOrEmpty(enumName) ? enumName : UnsignedOfSize(size),
            "ByteProperty" => !string.IsNullOrEmpty(enumName) ? enumName : "uint8_t",

            "DelegateProperty" => "FScriptDelegate",
            "MulticastDelegateProperty" => "FMulticastScriptDelegate",
            "MulticastInlineDelegateProperty" => "FMulticastInlineDelegate",
            "MulticastSparseDelegateProperty" => "FMulticastSparseDelegate",
            "FieldPathProperty" => "FFieldPath",

            // Unknown type (OptionalProperty is the common one) → raw bytes.
            _ => null,
        };

        return cppType is not null ? new CppDecl(cppType, "") : RawBytes(size);
    }

    private static string FormatPtrType(string prefix, string className, string fallback)
    {
        var name = !string.IsNullOrEmpty(className) ? className : fallback;
        return $"{prefix} {name}*";
    }

    /// <param name="decided">The spelling of a class-valued or enum inner, which takes more than its type to tell.</param>
    private static string MapInnerCppType(string innerType, string structType, string objClass,
                                          string? decided = null)
    {
        if (string.IsNullOrEmpty(innerType)) return "uint8_t";
        if (decided is not null) return decided;

        return innerType switch
        {
            "StructProperty" => !string.IsNullOrEmpty(structType) ? $"struct {structType}" : "uint8_t",
            "ObjectProperty" => FormatPtrType("class", objClass, "UObject"),
            "ClassProperty" => "UClass*",
            "WeakObjectProperty" => !string.IsNullOrEmpty(objClass) ? $"TWeakObjectPtr<class {objClass}>" : "TWeakObjectPtr<UObject>",
            "SoftObjectProperty" => !string.IsNullOrEmpty(objClass) ? $"TSoftObjectPtr<class {objClass}>" : "TSoftObjectPtr<UObject>",
            // [P3-SDK-INNERS] The scalar path's spellings, copied: otherwise a container of these is declared uint8_t.
            "SoftClassProperty" => "TSoftClassPtr<UObject>",
            "LazyObjectProperty" => !string.IsNullOrEmpty(objClass) ? $"TLazyObjectPtr<class {objClass}>" : "TLazyObjectPtr<UObject>",
            "AssetObjectProperty" => !string.IsNullOrEmpty(objClass) ? $"TAssetPtr<class {objClass}>" : "TAssetPtr<UObject>",   // [UE4-ASSETPTR-EXPORTS]
            "AssetClassProperty" => "TAssetSubclassOf<UObject>",
            "InterfaceProperty" => !string.IsNullOrEmpty(objClass) ? $"TScriptInterface<class {objClass}>" : "TScriptInterface<IInterface>",
            _ => MapScalarInnerType(innerType),
        };
    }

    private static string MapScalarInnerType(string innerType)
    {
        return innerType switch
        {
            "IntProperty" => "int32_t",
            "Int8Property" => "int8_t",
            "Int16Property" => "int16_t",
            "Int64Property" => "int64_t",
            "UInt16Property" => "uint16_t",
            "UInt32Property" => "uint32_t",
            "UInt64Property" => "uint64_t",
            "FloatProperty" => "float",
            "DoubleProperty" => "double",
            "BoolProperty" => "bool",
            "ByteProperty" => "uint8_t",
            "NameProperty" => "FName",
            "StrProperty" => "FString",
            "Utf8StrProperty" => "FUtf8String",
            "AnsiStrProperty" => "FAnsiString",
            "TextProperty" => "FText",
            "EnumProperty" => "uint8_t",
            "DelegateProperty" => "FScriptDelegate",     // [P3-SDK-INNERS] as the scalar path
            "FieldPathProperty" => "FFieldPath",
            _ => "uint8_t",
        };
    }

    // --- Header Emission ---

    private static void EmitFileHeader(StringBuilder sb)
    {
        sb.AppendLine("// Auto-generated by UE5CEDumper");
        sb.AppendLine("// https://github.com/bbfox0703/UE5CEDumper");
        sb.AppendLine();
    }

    private static void EmitClassHeaderFromSchema(StringBuilder sb, ClassInfoModel classInfo,
                                                  SdkTypeNames names, int index)
    {
        var superName = classInfo.SuperName;
        var fullPath = classInfo.FullPath;
        var fields = classInfo.Fields.Select(f => new SdkField(
            f.Name, f.Offset, f.Size * Math.Max(1, f.ArrayDim), f.TypeName, f.BoolFieldMask,
            MapCppDecl(f, names, fullPath), Count: f.ArrayDim)).ToList();

        bool packed = NeedsPacking(fullPath, fields, classInfo.PropertiesSize);
        if (packed) sb.AppendLine("#pragma pack(push, 1)");
        EmitStructOpening(sb, !string.IsNullOrEmpty(fullPath) ? fullPath : classInfo.Name,
            names.NameAt(index),
            string.IsNullOrEmpty(superName) ? "" : names.Super(index, classInfo.SuperAddress, superName));

        // The RAW super name still decides whether there is a super at all (PropertyOwnership).
        EmitStructBody(sb, fields, superName, classInfo.SuperPropertiesSize, classInfo.PropertiesSize,
                       classInfo.OwnPropertiesStart);
        if (packed) sb.AppendLine("#pragma pack(pop)");
    }

    /// <summary>
    /// [SDK-BP-UNALIGNED-TAIL-2026-12-30] Whether a compiler would round the struct up past its reflected size. The engine lays a
    /// Blueprint class out itself: it ends where its last variable does, and a child's first variable follows at once,
    /// which a rounded base pushes off its offset. Packed, it ends where it says; every gap is a member of its own, so no
    /// other offset moves. A native type's size is a compiler's own already.
    /// <para>The alignment is an upper bound, since a struct member's is not on the wire; packing one that did not need it
    /// changes no offset. <paramref name="fields"/> is the whole chain, base classes included.</para>
    /// </summary>
    private static bool NeedsPacking(string fullPath, List<SdkField> fields, int propsSize)
    {
        if (fullPath.TrimStart('/').StartsWith("Script/", StringComparison.Ordinal)) return false;
        int align = 1;
        foreach (var f in fields)
        {
            int one = f.Size / Math.Max(1, f.Count);
            int a = f.TypeName is "OptionalProperty" ? 1     // raw bytes
                  : f.TypeName is "NameProperty" or "WeakObjectProperty" ? 4
                  : one > 0 ? Math.Min(8, one & -one) : 1;
            align = Math.Max(align, a);
        }
        return propsSize % align != 0;
    }

    /// <summary>
    /// The comment naming the UE type, then <c>struct X : public Y</c> and the opening brace. The
    /// comment carries the UE name or path verbatim; <paramref name="cppName"/> and
    /// <paramref name="cppSuper"/> are already the C++ names [SDK-TYPE-NAMES].
    /// </summary>
    private static void EmitStructOpening(StringBuilder sb, string ueLabel, string cppName, string cppSuper)
    {
        sb.Append("// ").Append(ueLabel.Replace('\r', ' ').Replace('\n', ' ')).AppendLine();
        sb.Append("struct ").Append(cppName);
        if (!string.IsNullOrEmpty(cppSuper))
            sb.Append(" : public ").Append(cppSuper);
        sb.AppendLine();
        sb.AppendLine("{");
    }

    /// <summary>
    /// One field, normalised so the schema and live emitters share the layout logic instead of
    /// keeping two copies of it. <paramref name="Size"/> covers all <paramref name="Count"/> values of a C array
    /// property (<c>Type Name[N]</c>; 1 for any other).
    /// </summary>
    private readonly record struct SdkField(
        string Name, int Offset, int Size, string TypeName, int BoolMask, CppDecl Decl,
        string? UeName = null,   // set only when Name had to differ from the UE name
        int Count = 1);

    /// <summary>
    /// Emit the member list, padding and closing brace for one struct.
    ///
    /// <para><b>Inherited properties are dropped.</b> The DLL prepends the <b>entire</b>
    /// SuperStruct chain to the field list, so emitting all of them re-declares every base property
    /// inside a <c>struct X : public Super</c> that already inherits it — which compiles, and makes
    /// <c>offsetof</c> wrong for every derived class in the generated SDK. The boundary is the super's
    /// <c>PropertiesSize</c>, supplied by the DLL as <c>super_props_size</c>; the first-field
    /// heuristic is only a fallback for a DLL that does not send it, and it is a fallback
    /// precisely because it silently mis-splits when a derived class adds no properties of its own.</para>
    ///
    /// <para><b>Packed bitfield bools get real bitfields.</b> N <c>uint8 bX:1</c> flags
    /// that UE packed into ONE byte all arrive at the same offset with Size 1. Emitting a whole
    /// <c>bool</c> each would make the struct N−1 bytes too long from that point, and no padding could
    /// compensate because padding is only emitted when the next offset is ahead of the cursor. They
    /// are emitted as C++ bitfields at their true bit positions, with unnamed fillers for the
    /// bits UE left unused, so the byte reconstructs exactly.</para>
    /// </summary>
    private static void EmitStructBody(
        StringBuilder sb, List<SdkField> fields, string superName, int superPropsSize, int propsSize,
        int ownPropsStart = -1)
    {
        // Order by offset, then by bit position so a packed byte reads low bit first.
        var sorted = fields.OrderBy(f => f.Offset).ThenBy(f => f.BoolMask).ToList();

        // Where this class's OWN properties start. [USMAP-INHERITED-DUPES] The rule itself lives
        // in Core/PropertyOwnership, because the USMAP writer needs the same boundary, and one
        // copy of the layout logic cannot disagree with another. The reasoning below is kept here
        // because it is what the rule encodes.
        int ownStart = PropertyOwnership.OwnStartOffset(
            superName, superPropsSize, ownPropsStart,
            sorted.Count > 0 ? sorted[0].Offset : null);
        // ⚠ superPropsSize is one too HIGH when the super is an EMPTY USTRUCT. UE sets a
        // native struct's PropertiesSize from CppStructOps->GetSize() (Class.cpp:947), so
        // an empty base reports 1 — while C++ empty-base optimisation puts the derived
        // struct's first member at offset 0. `Offset >= 1` would then silently drop it, and
        // the trailing-padding pass would replace it with `uint8_t Pad_0001[0x0003]`.
        // UE 5.8.2 ships 62 such bases with 302 property-bearing children
        // (FEmptyPayload, the FMassFragment family, FEditorDataStorageColumn, ...).
        //
        // A NEGATIVE ownPropsStart means the DLL said nothing (or the class declares no
        // own properties) — it must NOT enter the comparison. Folding -1 or 0 in here
        // re-emits the entire inherited chain inside a struct that already inherits it.
        //
        // With no superPropsSize at all the first field's offset is the fallback, and it
        // is a fallback precisely because it mis-splits when a derived class adds nothing.
        var own = sorted.Where(f => f.Offset >= ownStart).ToList();
        int cursor = ownStart;

        // [SDK-MEMBER-NAMES] A UE name is not a C++ identifier: keywords, duplicates, spaces, a
        // generated Pad_XXXX and a type the struct spells all stopped the header compiling.
        // Named once, here, so the plain and the bitfield paths below cannot disagree.
        int layoutEnd = Math.Max(propsSize, own.Count > 0 ? own.Max(f => f.Offset + f.Size) : 0);
        var names = SdkMemberNames.Assign(own.ConvertAll(f => f.Name), own.Select(f => f.Decl.Type), layoutEnd);
        for (int k = 0; k < own.Count; k++)
        {
            if (!string.Equals(names[k], own[k].Name, StringComparison.Ordinal))
                own[k] = own[k] with { Name = names[k], UeName = own[k].Name };
        }

        for (int i = 0; i < own.Count; i++)
        {
            // Collect every field sharing this offset — a packed bitfield byte if they all
            // carry a single-bit mask.
            int j = i;
            while (j + 1 < own.Count && own[j + 1].Offset == own[i].Offset) j++;
            var group = own.GetRange(i, j - i + 1);
            bool packedBits = group.Count > 0 && group.TrueForAll(IsPackedBitfieldBool);

            if (own[i].Offset > cursor)
                EmitPadding(sb, cursor, own[i].Offset - cursor);

            if (packedBits)
            {
                EmitBitfieldByte(sb, group);
                cursor = own[i].Offset + 1;      // the whole group occupies ONE byte
            }
            else
            {
                foreach (var f in group)
                {
                    // `type name[extent];` — the extent MUST follow the identifier. See CppDecl.
                    // A C array's count comes before the extent of one value: `uint8_t Name[3][0x8];`.
                    sb.Append("    ").Append(f.Decl.Type).Append(' ').Append(f.Name)
                      .Append(f.Count > 1 ? $"[0x{f.Count:X}]" : "")
                      .Append(f.Decl.ArraySuffix).Append(';')
                      .Append(BuildFieldComment(f.Offset, f.Size, f.TypeName, f.BoolMask, f.UeName))
                      .AppendLine();
                }
                cursor = own[i].Offset + group[^1].Size;
            }
            i = j;
        }

        // ⚠ An EMPTY USTRUCT must be emitted EMPTY, or the generated header's offsets are
        // wrong even with the field above kept. UE reports its PropertiesSize
        // as 1, so this would emit `uint8_t Pad_0000[0x0001];` -- which makes the emitted base
        // NON-empty, defeats empty-base optimisation in the generated C++, and puts every
        // derived struct's first member at 1 where the game has it at 0. `struct X {};` is
        // already sizeof 1 in C++, so suppressing the pad keeps the size comment honest AND
        // reproduces the real layout. Narrow on purpose: only a struct with no own fields at
        // all and a PropertiesSize of exactly 1 -- a 4-byte opaque struct still needs its pad.
        bool emptyBase = own.Count == 0 && ownStart == 0 && propsSize == 1;
        if (propsSize > cursor && propsSize > 0 && !emptyBase)
            EmitPadding(sb, cursor, propsSize - cursor);

        sb.Append("}; // Size: 0x");
        sb.AppendLine(propsSize.ToString("X4"));
    }

    /// <summary>
    /// True for a bool that UE packed into a shared byte, i.e. its FieldMask names exactly one bit.
    /// A native <c>bool</c> has mask 0xFF and owns its byte; mask 0 means the DLL could not resolve
    /// one, and is deliberately treated as a native bool so an unknown never rewrites the layout.
    /// </summary>
    private static bool IsPackedBitfieldBool(SdkField f) =>
        f.TypeName == "BoolProperty" && f.BoolMask > 0 && (f.BoolMask & (f.BoolMask - 1)) == 0;

    /// <summary>
    /// Emit one byte's worth of packed bools as C++ bitfields at their true bit positions,
    /// filling the gaps UE left so bit N in the game is bit N in the generated struct.
    /// </summary>
    private static void EmitBitfieldByte(StringBuilder sb, List<SdkField> group)
    {
        int pendingFiller = 0;
        for (int bit = 0; bit < 8; bit++)
        {
            int mask = 1 << bit;
            var field = group.Find(f => f.BoolMask == mask);
            if (field.Name is null)
            {
                pendingFiller++;               // unused bit — accumulate
                continue;
            }
            if (pendingFiller > 0)
            {
                sb.Append("    uint8_t : ").Append(pendingFiller).Append(';')
                  .Append(" // unused bit").Append(pendingFiller > 1 ? "s" : "").AppendLine();
                pendingFiller = 0;
            }
            sb.Append("    uint8_t ").Append(field.Name).Append(" : 1;")
              .Append(BuildFieldComment(field.Offset, field.Size, field.TypeName, field.BoolMask, field.UeName))
              .AppendLine();
        }
        // [SDK-FLAG-BYTES-RUN-TOGETHER-2026-12-30] The byte is closed: the next one's flags would otherwise start in its unused bits.
        if (pendingFiller > 0)
            sb.Append("    uint8_t : ").Append(pendingFiller).Append(';')
              .Append(" // unused bit").Append(pendingFiller > 1 ? "s" : "").AppendLine();
    }

    private static void EmitClassHeaderFromLive(
        StringBuilder sb, string className, string superName, int propsSize,
        IReadOnlyList<LiveFieldValue> fields, string? fullPath, int superPropsSize,
        int ownPropsStart)
    {
        // One struct, no pool: its own name is the only one references can resolve to.
        var names = SdkTypeNames.Single(className, fullPath, superName);
        // [P3-SDK-GUESSED] Live Walker's "Guess?" rows are excluded from every export, and
        // their "?0x..." names do not compile. Their bytes stay covered, as padding.
        // [LW-SUBSYSTEM-COLLECTION] A synthetic row is no declared member either, and its name does not compile.
        var declared = fields.Where(f => !f.IsGuessed && !f.IsSynthetic).Select(f => new SdkField(
            f.Name, f.Offset, f.Size * Math.Max(1, f.FixedCount), f.TypeName,
            (f.FixedElements?.FirstOrDefault() ?? f).BoolFieldMask,
            MapCppDecl(f, names, fullPath), Count: f.FixedCount)).ToList();

        // Rows with no path are a view that is no class on screen: nothing says the engine laid it out.
        bool packed = fullPath is not null && NeedsPacking(fullPath, declared, propsSize);
        if (packed) sb.AppendLine("#pragma pack(push, 1)");
        EmitStructOpening(sb, !string.IsNullOrEmpty(fullPath) ? fullPath : className,
            names.NameAt(0),
            string.IsNullOrEmpty(superName) ? "" : names.Super(0, null, superName));
        EmitStructBody(sb, declared, superName, superPropsSize, propsSize, ownPropsStart);
        if (packed) sb.AppendLine("#pragma pack(pop)");
    }

    private static void EmitPadding(StringBuilder sb, int offset, int size)
    {
        sb.Append("    uint8_t Pad_");
        sb.Append(offset.ToString("X4"));
        sb.Append("[0x");
        sb.Append(size.ToString("X4"));
        sb.Append("];");
        sb.Append(BuildFieldComment(offset, size, "PADDING", 0));
        sb.AppendLine();
    }

    private static string BuildFieldComment(int offset, int size, string typeName, int boolMask,
                                            string? ueName = null)
    {
        var sb = new StringBuilder(60);
        sb.Append(" // 0x");
        sb.Append(offset.ToString("X4"));
        sb.Append(" (0x");
        sb.Append(size.ToString("X4"));
        sb.Append(") ");
        sb.Append(typeName);
        if (boolMask > 0)
        {
            sb.Append(" [Mask: 0x");
            sb.Append(boolMask.ToString("X2"));
            sb.Append(']');
        }
        // A renamed member keeps its real name findable: that is what anyone searching the header
        // types. A line break inside it would end the comment and put the rest of the name in code.
        if (ueName is not null)
            sb.Append(" [UE name: ").Append(ueName.Replace('\r', ' ').Replace('\n', ' ')).Append(']');
        return sb.ToString();
    }

    // --- Enum and Function Generation ---

    /// <summary>
    /// Generate a C++ enum class definition from an EnumDefinition.
    /// </summary>
    public static string GenerateEnumDefinition(EnumDefinition enumDef, string? underlyingType = null)
    {
        var sb = new StringBuilder(enumDef.Entries.Count * 40 + 100);
        sb.Append("enum class ");
        sb.Append(enumDef.Name);
        sb.Append(" : ");
        // When the caller does not pin the underlying type, infer the minimal width
        // from the entry values rather than always emitting uint8_t. Mirrors Dumper-7's
        // fix for "uint64 enums being uint8": a value > 255 truncated to uint8_t would
        // not even compile. (Inference can still under-size a wide enum whose values all
        // happen to fit a narrower type, but it never produces a non-compiling header.)
        sb.AppendLine(underlyingType ?? InferEnumUnderlyingType(enumDef.Entries));
        sb.AppendLine("{");

        foreach (var entry in enumDef.Entries)
        {
            sb.Append("    ");
            sb.Append(entry.Name);
            sb.Append(" = ");
            sb.Append(entry.Value);
            sb.AppendLine(",");
        }

        sb.AppendLine("};");
        return sb.ToString();
    }

    /// <summary>
    /// Pick the narrowest fixed-width C++ integer type that can represent every enum
    /// entry value. Negative values select a signed type; otherwise unsigned. Defaults
    /// to uint8_t for an empty set (UE's typical underlying type).
    /// </summary>
    internal static string InferEnumUnderlyingType(List<EnumEntryValue> entries)
    {
        if (entries.Count == 0) return "uint8_t";

        long min = long.MaxValue, max = long.MinValue;
        foreach (var e in entries)
        {
            if (e.Value < min) min = e.Value;
            if (e.Value > max) max = e.Value;
        }

        if (min < 0)
        {
            if (min >= sbyte.MinValue && max <= sbyte.MaxValue) return "int8_t";
            if (min >= short.MinValue && max <= short.MaxValue) return "int16_t";
            if (min >= int.MinValue && max <= int.MaxValue) return "int32_t";
            return "int64_t";
        }

        if (max <= byte.MaxValue) return "uint8_t";
        if (max <= ushort.MaxValue) return "uint16_t";
        if (max <= uint.MaxValue) return "uint32_t";
        return "uint64_t";
    }

    /// <summary>
    /// Generate a C++ function signature comment from a FunctionInfoModel.
    /// </summary>
    public static string GenerateFunctionSignature(FunctionInfoModel func)
    {
        var sb = new StringBuilder(func.Params.Count * 30 + 80);

        // Return type
        var retType = "void";
        if (!string.IsNullOrEmpty(func.ReturnType))
            retType = MapFunctionParamType(func.ReturnType);

        sb.Append("    ");
        sb.Append(retType);
        sb.Append(' ');
        sb.Append(func.Name);
        sb.Append('(');

        // The arguments: not the return, and not a Blueprint function's locals ([FUNCPARM-CONSUMERS])
        bool first = true;
        foreach (var p in func.InputParams)
        {
            if (!first) sb.Append(", ");
            first = false;

            var pType = MapFunctionParamType(p.TypeName);
            if (p.IsOut) sb.Append("/* out */ ");
            sb.Append(pType);
            sb.Append(' ');
            sb.Append(p.Name);
        }

        sb.Append(");");

        // Address comment
        if (!string.IsNullOrEmpty(func.Address))
        {
            sb.Append(" // ");
            sb.Append(func.Address);
        }

        return sb.ToString();
    }

    private static string MapFunctionParamType(string typeName)
    {
        return typeName switch
        {
            "IntProperty" => "int32_t",
            "Int8Property" => "int8_t",
            "Int16Property" => "int16_t",
            "Int64Property" => "int64_t",
            "UInt16Property" => "uint16_t",
            "UInt32Property" => "uint32_t",
            "UInt64Property" => "uint64_t",
            "FloatProperty" => "float",
            "DoubleProperty" => "double",
            "BoolProperty" => "bool",
            "ByteProperty" => "uint8_t",
            "NameProperty" => "FName",
            "StrProperty" => "FString",
            "Utf8StrProperty" => "FUtf8String",
            "AnsiStrProperty" => "FAnsiString",
            "TextProperty" => "FText",
            "ObjectProperty" => "UObject*",
            "ClassProperty" => "UClass*",
            "StructProperty" => "void*",
            "ArrayProperty" => "TArray<uint8_t>",
            _ => "void*",
        };
    }
}
