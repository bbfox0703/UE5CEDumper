using System.Text.Json.Serialization;

namespace UE5DumpUI.Models;

// ---------------------------------------------------------------------------
// DTOs for parsing a "Dump All" JSON-Lines file (produced by
// Services.DumpAllService). One JSON object per line, keyed by "kind":
//   meta    — first line (engine/module/version header)
//   class   — one per class-like object: name/addr/path/super/props/funcs (each
//             function with its params)
//   struct  — a class line's shape without funcs, for a ScriptStruct / UserDefinedStruct
//   enum    — name/addr/path plus entries (name, value)
//   error   — a walk or the enum list that failed (ignored by the browser)
//   summary — last line (counters, ignored)
//
// System.Text.Json ignores unknown properties, so every line can be probed by
// deserializing into DumpClassLine (which captures "kind" + the class fields, a
// struct line's too); the "meta" and "enum" lines are re-read into their own types. All
// deserialization goes through the source-generated DumpJsonlContext — the UI
// is Native-AOT / trimmed, so reflection-based JSON is unavailable.
// ---------------------------------------------------------------------------

/// <summary>A "class" line: a class-like UObject plus its properties and functions.</summary>
public sealed class DumpClassLine
{
    [JsonPropertyName("kind")]  public string Kind  { get; set; } = "";
    [JsonPropertyName("name")]  public string Name  { get; set; } = "";
    [JsonPropertyName("addr")]  public string Addr  { get; set; } = "";
    [JsonPropertyName("path")]  public string Path  { get; set; } = "";
    [JsonPropertyName("meta")]  public string Meta  { get; set; } = "";
    [JsonPropertyName("super")] public string Super { get; set; } = "";
    [JsonPropertyName("props")] public List<DumpPropLine>? Props { get; set; }
    [JsonPropertyName("funcs")] public List<DumpFuncLine>? Funcs { get; set; }
}

/// <summary>One property inside a class line.</summary>
public sealed class DumpPropLine
{
    [JsonPropertyName("name")]              public string  Name            { get; set; } = "";
    [JsonPropertyName("type")]              public string  Type            { get; set; } = "";
    [JsonPropertyName("offset")]            public int     Offset          { get; set; }
    [JsonPropertyName("size")]              public int     Size            { get; set; }
    /// <summary>How many values the property holds (<c>int Stats[3]</c>); absent for one.</summary>
    [JsonPropertyName("array_dim")]         public int?    ArrayDim        { get; set; }
    [JsonPropertyName("struct_type")]       public string? StructType      { get; set; }
    [JsonPropertyName("inner_type")]        public string? InnerType       { get; set; }
    [JsonPropertyName("inner_struct_type")] public string? InnerStructType { get; set; }
    [JsonPropertyName("obj_class")]         public string? ObjClass        { get; set; }
    [JsonPropertyName("enum")]              public string? Enum            { get; set; }
    // [DUMP-CONTAINER-TYPES-2026-12-30] what a container holds: its type, and the struct, class or enum of that type
    [JsonPropertyName("inner_obj_class")] public string? InnerObjClass { get; set; }
    [JsonPropertyName("inner_enum")] public string? InnerEnum { get; set; }
    [JsonPropertyName("key_type")] public string? KeyType { get; set; }
    [JsonPropertyName("key_struct_type")] public string? KeyStructType { get; set; }
    [JsonPropertyName("key_obj_class")] public string? KeyObjClass { get; set; }
    [JsonPropertyName("key_enum")] public string? KeyEnum { get; set; }
    [JsonPropertyName("value_type")] public string? ValueType { get; set; }
    [JsonPropertyName("value_struct_type")] public string? ValueStructType { get; set; }
    [JsonPropertyName("value_obj_class")] public string? ValueObjClass { get; set; }
    [JsonPropertyName("value_enum")] public string? ValueEnum { get; set; }
    [JsonPropertyName("elem_type")] public string? ElemType { get; set; }
    [JsonPropertyName("elem_struct_type")] public string? ElemStructType { get; set; }
    [JsonPropertyName("elem_obj_class")] public string? ElemObjClass { get; set; }
    [JsonPropertyName("elem_enum")] public string? ElemEnum { get; set; }
    /// <summary>[DUMP-BOOL-BIT-2026-12-30] A bool's bits in its byte: one bit for a packed flag, 0xFF for a byte of its own.</summary>
    [JsonPropertyName("bool_mask")] public long? BoolMask { get; set; }
}

/// <summary>One function inside a class line.</summary>
public sealed class DumpFuncLine
{
    [JsonPropertyName("name")]        public string Name       { get; set; } = "";
    [JsonPropertyName("addr")]        public string Addr       { get; set; } = "";
    [JsonPropertyName("return_type")] public string ReturnType { get; set; } = "";
    [JsonPropertyName("num_parms")]   public int    NumParms   { get; set; }
    /// <summary>[EXTPR-539-540-2026-10-02] The parameters, the return included; null in a dump that recorded
    /// only the count.</summary>
    [JsonPropertyName("params")]      public List<DumpFuncParamLine>? Params { get; set; }
}

/// <summary>One parameter of a dumped function. A struct parameter's members are not repeated here: the
/// struct's own line carries them.</summary>
public sealed class DumpFuncParamLine
{
    [JsonPropertyName("name")]        public string  Name       { get; set; } = "";
    [JsonPropertyName("type")]        public string  Type       { get; set; } = "";
    [JsonPropertyName("offset")]      public int     Offset     { get; set; }
    [JsonPropertyName("size")]        public int     Size       { get; set; }
    [JsonPropertyName("out")]         public bool    Out        { get; set; }
    [JsonPropertyName("ret")]         public bool    Ret        { get; set; }
    [JsonPropertyName("struct_type")] public string? StructType { get; set; }
    [JsonPropertyName("obj_class")]   public string? ObjClass   { get; set; }
}

/// <summary>[EXTPR-539-540-2026-10-02] An "enum" line.</summary>
public sealed class DumpEnumLine
{
    [JsonPropertyName("kind")]    public string Kind { get; set; } = "";
    [JsonPropertyName("name")]    public string Name { get; set; } = "";
    [JsonPropertyName("addr")]    public string Addr { get; set; } = "";
    [JsonPropertyName("path")]    public string Path { get; set; } = "";
    [JsonPropertyName("entries")] public List<DumpEnumEntryLine>? Entries { get; set; }
}

/// <summary>One enumerator of an enum line.</summary>
public sealed class DumpEnumEntryLine
{
    [JsonPropertyName("name")]  public string Name  { get; set; } = "";
    [JsonPropertyName("value")] public long   Value { get; set; }
}

/// <summary>The "meta" header line — surfaced in the browser header bar.</summary>
public sealed class DumpMetaLine
{
    [JsonPropertyName("kind")]         public string Kind        { get; set; } = "";
    [JsonPropertyName("ue_version")]   public int    UeVersion   { get; set; }
    [JsonPropertyName("module")]       public string Module      { get; set; } = "";
    [JsonPropertyName("gobjects")]     public string GObjects    { get; set; } = "";
    [JsonPropertyName("gworld")]       public string GWorld      { get; set; } = "";
    [JsonPropertyName("object_count")] public int    ObjectCount { get; set; }
    [JsonPropertyName("pe_hash")]      public string PeHash      { get; set; } = "";
    [JsonPropertyName("dumped_at")]    public string DumpedAt    { get; set; } = "";
    [JsonPropertyName("dumper_build")] public int    DumperBuild { get; set; }
    /// <summary>[EXTPR-539-540-2026-10-02] "objects" on Dump All's object index, which shares the class dump's
    /// extension; empty on a class dump.</summary>
    [JsonPropertyName("file")]         public string File        { get; set; } = "";
    /// <summary>The object index's class dump, by file name.</summary>
    [JsonPropertyName("class_dump")]   public string ClassDump   { get; set; } = "";
}

/// <summary>[EXTPR-539-540-2026-10-02] What the summary line says about the enum list: whether it was read,
/// whether member names could be, and whether it was cut short. Null / false when the file has no such keys
/// (a dump written without them, or one cut off before its summary).</summary>
public sealed class DumpSummaryLine
{
    [JsonPropertyName("enums_listed")]      public bool? EnumsListed     { get; set; }
    [JsonPropertyName("enum_names_failed")] public bool  EnumNamesFailed { get; set; }
    [JsonPropertyName("enums_truncated")]   public bool  EnumsTruncated  { get; set; }
}

/// <summary>Source-generated JSON context (AOT/trimming — reflection JSON is disabled).</summary>
[JsonSerializable(typeof(DumpClassLine))]
[JsonSerializable(typeof(DumpMetaLine))]
[JsonSerializable(typeof(DumpEnumLine))]
[JsonSerializable(typeof(DumpSummaryLine))]
internal partial class DumpJsonlContext : JsonSerializerContext
{
}

// ---------------------------------------------------------------------------
// Flattened, searchable view of the dump.
// ---------------------------------------------------------------------------

/// <summary>Category of a flattened dump row.</summary>
public enum DumpEntryKind
{
    Class,
    Property,
    Function,
    Struct,
    Enum,
    Enumerator,
}

/// <summary>
/// One flattened, searchable metadata item — a class, struct or enum, or one of
/// its members. Members carry their owning type's <see cref="Path"/>,
/// <see cref="ClassAddr"/> and <see cref="OwnerKind"/> so a single per-type live
/// match (see DumpExplorerViewModel) classifies the whole family and every row
/// can jump to the live type object.
///
/// <see cref="IsMatched"/> / <see cref="LiveAddr"/> are the only mutable fields —
/// set during the live-match pass; everything else is fixed at parse time.
/// </summary>
public sealed class DumpEntry
{
    public DumpEntryKind Kind { get; init; }

    /// <summary>The row's own name: a type's, a member's or an enumerator's.</summary>
    public string Name { get; init; } = "";

    /// <summary>Owning type name (empty for a class, struct or enum row).</summary>
    public string OwnerClass { get; init; } = "";

    /// <summary>[EXTPR-539-540-2026-10-02] What the owning type is: Class, Struct or Enum (for a class, struct
    /// or enum row, its own kind). Half of the live-match key, because a class and a struct can share a short
    /// name.</summary>
    public DumpEntryKind OwnerKind { get; init; } = DumpEntryKind.Class;

    /// <summary>The owning type's SHORT name — with <see cref="OwnerKind"/>, the row's live-match key. For a
    /// class, struct or enum row that's its own <see cref="Name"/>; for a member it's the
    /// <see cref="OwnerClass"/>. Matched by name (not full path) because the live object list
    /// (get_object_list) only exposes the short FName — see DumpExplorerViewModel.BuildLiveTypeIndexAsync.</summary>
    public string OwningClassName =>
        Kind is DumpEntryKind.Class or DumpEntryKind.Struct or DumpEntryKind.Enum ? Name : OwnerClass;

    /// <summary>Type summary: property type (+ inner/struct/enum), function
    /// signature, a class's or struct's super name, an enum's entry count, or an
    /// enumerator's value.</summary>
    public string TypeInfo { get; init; } = "";

    /// <summary>A property row's offset within its owning type; -1 on every row that is not a property.</summary>
    public int Offset { get; init; } = -1;

    /// <summary>Object path of the owning type (display + Copy path only — NOT
    /// the match key; see <see cref="OwningClassName"/>).</summary>
    public string Path { get; init; } = "";

    /// <summary>The owning type object's address AS RECORDED in the dump (dump-time).</summary>
    public string ClassAddr { get; init; } = "";

    /// <summary>Native code address of a function row (reference only — not a UObject).</summary>
    public string FuncAddr { get; init; } = "";

    /// <summary>Lower-cased search haystack (name + owner + type + path), precomputed.</summary>
    public string Haystack { get; init; } = "";

    // --- Live-match state (mutable) ---

    /// <summary>True when the owning type resolves to a live object in the
    /// currently-connected game.</summary>
    public bool IsMatched { get; set; }

    /// <summary>The owning type's CURRENT live address (jump target); empty when unmatched.</summary>
    public string LiveAddr { get; set; } = "";

    // --- Display helpers ---

    public string KindLabel => Kind switch
    {
        DumpEntryKind.Class      => "Class",
        DumpEntryKind.Property   => "Prop",
        DumpEntryKind.Function   => "Func",
        DumpEntryKind.Struct     => "Struct",
        DumpEntryKind.Enum       => "Enum",
        DumpEntryKind.Enumerator => "Enumerator",
        _                        => "",
    };

    public string OffsetDisplay => Offset >= 0 ? $"0x{Offset:X}" : "";
}

/// <summary>Parsed dump: the meta header plus the flattened searchable corpus.</summary>
public sealed class DumpFileModel
{
    public DumpMetaLine? Meta { get; init; }
    public List<DumpEntry> Entries { get; init; } = new();
    public int ClassCount { get; init; }
    public int StructCount { get; init; }
    public int EnumCount { get; init; }
    public int PropertyCount { get; init; }
    public int FunctionCount { get; init; }

    /// <summary>[EXTPR-539-540-2026-10-02] The summary line's enum flags (<see cref="DumpSummaryLine"/>).</summary>
    public bool? EnumsListed { get; init; }
    public bool EnumNamesFailed { get; init; }
    public bool EnumsTruncated { get; init; }

    /// <summary>The file is Dump All's object index, not a class dump: nothing in it was read past its meta
    /// line. <see cref="ClassDumpFile"/> names the class dump to open instead.</summary>
    public bool IsObjectIndex { get; init; }
    public string ClassDumpFile { get; init; } = "";
}
