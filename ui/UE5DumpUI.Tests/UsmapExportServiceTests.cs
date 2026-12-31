using System.Linq;
using UE5DumpUI.Core;
using UE5DumpUI.Helpers;
using UE5DumpUI.Models;
using UE5DumpUI.Services;
using Xunit;

namespace UE5DumpUI.Tests;

public class UsmapExportServiceTests
{
    private static List<EnumDefinition> CreateTestEnums() =>
    [
        new EnumDefinition
        {
            Address = "0x100", Name = "EGameMode", FullPath = "/Script/Engine.EGameMode",
            Entries =
            [
                new EnumEntryValue { Value = 0, Name = "None" },
                new EnumEntryValue { Value = 1, Name = "Walking" },
                new EnumEntryValue { Value = 2, Name = "Flying" },
            ],
        },
    ];

    private static List<ClassInfoModel> CreateTestStructs() =>
    [
        new ClassInfoModel
        {
            Name = "AActor", FullPath = "/Script/Engine.Actor",
            SuperName = "UObject", PropertiesSize = 0x40,
            Fields =
            [
                new FieldInfoModel { Name = "bHidden", TypeName = "BoolProperty", Offset = 0x28, Size = 1 },
                new FieldInfoModel { Name = "InitialLifeSpan", TypeName = "FloatProperty", Offset = 0x30, Size = 4 },
            ],
        },
    ];

    [Fact]
    public void BuildUsmap_Header_CarriesTheVersioningFieldItsVersionRequires()
    {
        var bytes = UsmapExportService.BuildUsmap([], []);

        // Magic 0x30C4, little-endian.
        Assert.True(bytes.Length >= 16, "USMAP too short");
        Assert.Equal(0xC4, bytes[0]);
        Assert.Equal(0x30, bytes[1]);
        Assert.Equal(4, bytes[2]);                       // ExplicitEnumValues

        // Bytes 3..6 are the int32 bHasVersionInfo, mandatory for version >= 1. Without this
        // field a file is unopenable: a reader consumes four bytes here, so without them it
        // eats the low bytes of the payload size and throws before reading a single name.
        Assert.Equal(0, BitConverter.ToInt32(bytes, 3));
        Assert.Equal(0, bytes[7]);                       // compression = None

        UsmapFile.Parse(bytes);                          // and the whole file must round-trip
    }

    [Fact]
    public void BuildUsmap_EmptyData_HasZeroCounts()
    {
        var f = UsmapFile.Parse(UsmapExportService.BuildUsmap([], []));

        // "None" is pre-registered so the write pass never has to extend the table.
        Assert.Equal(new[] { "None" }, f.Names);
        Assert.Empty(f.Enums);
        Assert.Empty(f.Structs);
    }

    [Fact]
    public void BuildUsmap_NameTable_DeduplicatesNames()
    {
        // Two structs that share the "UObject" super name
        var structs = new List<ClassInfoModel>
        {
            new() { Name = "AActor", SuperName = "UObject", Fields = [] },
            new() { Name = "APawn", SuperName = "UObject", Fields = [] },
        };

        var f = UsmapFile.Parse(UsmapExportService.BuildUsmap([], structs));

        Assert.Contains("AActor", f.Names);
        Assert.Contains("UObject", f.Names);
        Assert.Contains("APawn", f.Names);
        Assert.Single(f.Names, n => n == "UObject");         // shared super registered once
        Assert.Equal("UObject", f.Structs[0].Super);
        Assert.Equal("UObject", f.Structs[1].Super);
    }

    [Fact]
    public void BuildUsmap_SimpleStruct_CorrectPropertyEncoding()
    {
        var structs = new List<ClassInfoModel>
        {
            new()
            {
                Name = "FMyStruct", SuperName = "", PropertiesSize = 8,
                Fields =
                [
                    new FieldInfoModel { Name = "X", TypeName = "FloatProperty", Offset = 0, Size = 4 },
                    new FieldInfoModel { Name = "Y", TypeName = "FloatProperty", Offset = 4, Size = 4 },
                ],
            },
        };

        var f = UsmapFile.Parse(UsmapExportService.BuildUsmap([], structs));

        Assert.Empty(f.Enums);
        var st = Assert.Single(f.Structs);
        Assert.Equal("FMyStruct", st.Name);
        Assert.Null(st.Super);
        Assert.Equal(2, st.Props.Count);
        Assert.Equal(new[] { "X", "Y" }, st.Props.Select(p => p.Name));

        // ArrayDim is 1 for a scalar and occupies ONE byte. A 2-byte 0 would both slide the
        // stream and tell a reader to register no schema slots at all.
        Assert.All(st.Props, p => Assert.Equal(1, p.ArrayDim));
        Assert.Equal(new ushort[] { 0, 1 }, st.Props.Select(p => p.SchemaIndex));
        Assert.Equal(2, st.SlotCount);
    }

    [Fact]
    public void BuildUsmap_EnumProperty_RecursiveEncoding()
    {
        var enums = CreateTestEnums();
        var structs = new List<ClassInfoModel>
        {
            new()
            {
                Name = "FEnumStruct", Fields =
                [
                    new FieldInfoModel
                    {
                        Name = "Mode", TypeName = "EnumProperty",
                        EnumName = "EGameMode", Offset = 0, Size = 1,
                    },
                ],
            },
        };

        var bytes = UsmapExportService.BuildUsmap(enums, structs);
        Assert.True(bytes.Length > 12);
    }

    [Fact]
    public void BuildUsmap_ArrayOfStruct_NestedEncoding()
    {
        var structs = new List<ClassInfoModel>
        {
            new()
            {
                Name = "FParent", Fields =
                [
                    new FieldInfoModel
                    {
                        Name = "Items", TypeName = "ArrayProperty",
                        InnerType = "StructProperty", InnerStructType = "FVector",
                        Offset = 0, Size = 16,
                    },
                ],
            },
        };

        var bytes = UsmapExportService.BuildUsmap([], structs);
        Assert.True(bytes.Length > 12);
    }

    [Fact]
    public void BuildUsmap_MapProperty_KeyValueEncoding()
    {
        var structs = new List<ClassInfoModel>
        {
            new()
            {
                Name = "FMapHolder", Fields =
                [
                    new FieldInfoModel
                    {
                        Name = "Lookup", TypeName = "MapProperty",
                        KeyType = "StrProperty", ValueType = "IntProperty",
                        Offset = 0, Size = 80,
                    },
                ],
            },
        };

        var bytes = UsmapExportService.BuildUsmap([], structs);
        Assert.True(bytes.Length > 12);
    }

    [Fact]
    public void BuildUsmap_WithEnums_CorrectEntries()
    {
        var f = UsmapFile.Parse(UsmapExportService.BuildUsmap(CreateTestEnums(), []));

        var e = Assert.Single(f.Enums);
        Assert.Equal("EGameMode", e.Name);
        Assert.Equal(3, e.Members.Count);
        Assert.Equal(new[] { "None", "Walking", "Flying" }, e.Members.Select(m => m.Name));

        // The member count is a uint16 (LargeEnums) and each member carries its explicit int64
        // value (ExplicitEnumValues) — an enum with gaps is not flattened to 0..N-1.
        Assert.Equal(new long[] { 0, 1, 2 }, e.Members.Select(m => m.Value));
    }

    [Fact]
    public void MapPropertyType_KnownTypes_ReturnCorrect()
    {
        Assert.Equal(UsmapExportService.EPropertyType.IntProperty,
            UsmapExportService.MapPropertyType("IntProperty"));
        Assert.Equal(UsmapExportService.EPropertyType.FloatProperty,
            UsmapExportService.MapPropertyType("FloatProperty"));
        Assert.Equal(UsmapExportService.EPropertyType.ArrayProperty,
            UsmapExportService.MapPropertyType("ArrayProperty"));
        Assert.Equal(UsmapExportService.EPropertyType.MapProperty,
            UsmapExportService.MapPropertyType("MapProperty"));
        Assert.Equal(UsmapExportService.EPropertyType.EnumProperty,
            UsmapExportService.MapPropertyType("EnumProperty"));
        Assert.Equal(UsmapExportService.EPropertyType.StructProperty,
            UsmapExportService.MapPropertyType("StructProperty"));
    }

    [Fact]
    public void MapPropertyType_UnknownType_ReturnsUnknown()
    {
        Assert.Equal(UsmapExportService.EPropertyType.Unknown,
            UsmapExportService.MapPropertyType("SomeFutureProperty"));
    }

    [Fact]
    public void MapPropertyType_Utf8StrProperty_ReturnsUtf8Str()
    {
        Assert.Equal(UsmapExportService.EPropertyType.Utf8StrProperty,
            UsmapExportService.MapPropertyType("Utf8StrProperty"));
    }

    [Fact]
    public void MapPropertyType_AnsiStrProperty_ReturnsAnsiStr()
    {
        Assert.Equal(UsmapExportService.EPropertyType.AnsiStrProperty,
            UsmapExportService.MapPropertyType("AnsiStrProperty"));
    }

    // [UE4-ASSETPTR-EXPORTS] UE 4.11-4.17's soft pointers -- AssetObjectProperty / AssetClassProperty, renamed Soft* in
    // 4.18 -- take the canonical slot the enum already reserves for them, AssetObjectProperty = 16 (the class flavour too,
    // as SoftClass shares SoftObject's). Left unmapped, they would be Unknown: a 0xFF no reader can skip.

    [Theory]
    [InlineData("AssetObjectProperty")]
    [InlineData("AssetClassProperty")]
    public void MapPropertyType_UE4AssetPointers_TakeTheAssetObjectSlot(string typeName)
    {
        Assert.Equal(UsmapExportService.EPropertyType.AssetObjectProperty,
            UsmapExportService.MapPropertyType(typeName));
        Assert.Equal(16, (byte)UsmapExportService.MapPropertyType(typeName));
    }

    [Theory]
    [InlineData("AssetObjectProperty")]
    [InlineData("AssetClassProperty")]
    public void WritePropertyType_UE4AssetPointer_AloneAndAsAnArrayInner_WritesTheSlotAndNothingAfter(string typeName)
    {
        // Like the soft pointers, no extra type data: [16] alone, [ArrayProperty=8][16] as an inner.
        var nameTable = new UsmapExportService.NameTable();
        byte[] Write(FieldInfoModel f)
        {
            using var ms = new MemoryStream();
            var w = new BinaryWriter(ms);
            UsmapExportService.WritePropertyType(w, f, nameTable);
            w.Flush();
            return ms.ToArray();
        }

        Assert.Equal(new byte[] { 16 }, Write(new FieldInfoModel { TypeName = typeName, ObjClassName = "World" }));
        Assert.Equal(new byte[] { 8, 16 }, Write(new FieldInfoModel
        {
            TypeName = "ArrayProperty", InnerType = typeName, InnerObjClass = "World",
        }));
    }

    [Fact]
    public void MapPropertyType_OptionalProperty_ReturnsOptional()
    {
        Assert.Equal(UsmapExportService.EPropertyType.OptionalProperty,
            UsmapExportService.MapPropertyType("OptionalProperty"));
    }

    [Fact]
    public void WritePropertyType_OptionalStruct_WritesTypeThenInnerStruct()
    {
        // TOptional<FVector> → [OptionalProperty=28][StructProperty=9][name idx of "FVector"].
        var nameTable = new UsmapExportService.NameTable();
        var field = new FieldInfoModel
        {
            TypeName = "OptionalProperty",
            InnerType = "StructProperty",
            InnerStructType = "FVector",
        };

        using var ms = new MemoryStream();
        var w = new BinaryWriter(ms);
        UsmapExportService.WritePropertyType(w, field, nameTable);
        w.Flush();
        var bytes = ms.ToArray();

        Assert.Equal(28, bytes[0]);                       // OptionalProperty
        Assert.Equal(9, bytes[1]);                        // inner StructProperty
        Assert.True(bytes.Length > 2);                    // followed by the struct name index
        Assert.Equal(0, nameTable.GetOrAdd("FVector"));   // "FVector" was registered (idx 0)
    }

    [Fact]
    public void WritePropertyType_OptionalObject_WritesTypeThenInnerObjectNoExtra()
    {
        // TOptional<UObject*> → [OptionalProperty=28][ObjectProperty=4], no trailing data.
        var nameTable = new UsmapExportService.NameTable();
        var field = new FieldInfoModel { TypeName = "OptionalProperty", InnerType = "ObjectProperty" };

        using var ms = new MemoryStream();
        var w = new BinaryWriter(ms);
        UsmapExportService.WritePropertyType(w, field, nameTable);
        w.Flush();
        var bytes = ms.ToArray();

        Assert.Equal(new byte[] { 28, 4 }, bytes);  // ObjectProperty writes no extra bytes
    }

    // ---- [A4-USMAP-CONTAINER-ENUM] a container inner's TEnumAsByte takes the canonical enum shape too ----

    [Fact]
    public void WritePropertyType_ArrayOfTEnumAsByte_WritesTheCanonicalEnumShape()
    {
        // TArray<TEnumAsByte<E>> -> [ArrayProperty=8][EnumProperty=26][ByteProperty=0][E]. A bare [8][0] would have a consumer
        // read one byte per element against the FName UE 5.8 serializes for each (PropertyByte.cpp).
        var nameTable = new UsmapExportService.NameTable();
        nameTable.GetOrAdd("EObjectTypeQuery");
        var field = new FieldInfoModel
        {
            TypeName = "ArrayProperty", InnerType = "ByteProperty", InnerEnumName = "EObjectTypeQuery",
        };

        using var ms = new MemoryStream();
        var w = new BinaryWriter(ms);
        UsmapExportService.WritePropertyType(w, field, nameTable);
        w.Flush();

        Assert.Equal(new byte[] { 8, 26, 0, 0, 0, 0, 0 }, ms.ToArray());   // enum name index 0, as int32
    }

    [Fact]
    public void WritePropertyType_MapWithEnumKeyAndValue_WritesEachItsOwnEnum()
    {
        // A TEnumAsByte key and an EnumProperty value: each carries its OWN enum -- the map passed "" for both.
        var nameTable = new UsmapExportService.NameTable();
        nameTable.GetOrAdd("EKey");      // idx 0
        nameTable.GetOrAdd("EValue");    // idx 1
        var field = new FieldInfoModel
        {
            TypeName = "MapProperty",
            KeyType = "ByteProperty", KeyEnumName = "EKey",
            ValueType = "EnumProperty", ValueEnumName = "EValue",
        };

        using var ms = new MemoryStream();
        var w = new BinaryWriter(ms);
        UsmapExportService.WritePropertyType(w, field, nameTable);
        w.Flush();
        var bytes = ms.ToArray();

        Assert.Equal((byte)UsmapExportService.EPropertyType.MapProperty, bytes[0]);
        Assert.Equal(new byte[] { 26, 0, 0, 0, 0, 0, 26, 0, 1, 0, 0, 0 }, bytes[1..]);
    }

    // ---- [A4-USMAP-CONTAINER-ENUM], the Set and Optional arms ----

    [Fact]
    public void WritePropertyType_SetOfTEnumAsByte_WritesTheCanonicalEnumShape()
    {
        var nameTable = new UsmapExportService.NameTable();
        nameTable.GetOrAdd("EObjectTypeQuery");   // idx 0
        var field = new FieldInfoModel
        {
            TypeName = "SetProperty", ElemType = "ByteProperty", ElemEnumName = "EObjectTypeQuery",
        };

        using var ms = new MemoryStream();
        var w = new BinaryWriter(ms);
        UsmapExportService.WritePropertyType(w, field, nameTable);
        w.Flush();

        Assert.Equal(new byte[] { 25, 26, 0, 0, 0, 0, 0 }, ms.ToArray());   // [Set][Enum][Byte][E]
    }

    [Fact]
    public void WritePropertyType_OptionalOfTEnumAsByte_WritesTheCanonicalEnumShape()
    {
        var nameTable = new UsmapExportService.NameTable();
        nameTable.GetOrAdd("EObjectTypeQuery");   // idx 0
        var field = new FieldInfoModel
        {
            TypeName = "OptionalProperty", InnerType = "ByteProperty", InnerEnumName = "EObjectTypeQuery",
        };

        using var ms = new MemoryStream();
        var w = new BinaryWriter(ms);
        UsmapExportService.WritePropertyType(w, field, nameTable);
        w.Flush();

        Assert.Equal(new byte[] { 28, 26, 0, 0, 0, 0, 0 }, ms.ToArray());   // [Optional][Enum][Byte][E]
    }

    [Fact]
    public void WritePropertyType_ArrayOfPlainBytes_StaysAByteArray()
    {
        // The control: no enum, no fake enum shape.
        var nameTable = new UsmapExportService.NameTable();
        var field = new FieldInfoModel { TypeName = "ArrayProperty", InnerType = "ByteProperty" };

        using var ms = new MemoryStream();
        var w = new BinaryWriter(ms);
        UsmapExportService.WritePropertyType(w, field, nameTable);
        w.Flush();

        Assert.Equal(new byte[] { 8, 0 }, ms.ToArray());
    }

    // ---- [USMAP-NESTED-CONTAINER-2026-12-30] a container's own inner is written whole ----

    /// <summary>What the DLL says of one property, exported and read back. Array 8, Set 25, Map 24, Optional 28, Int 2,
    /// Name 5, Object 4, Byte 0, UInt32 19, UInt16 20.</summary>
    [Theory]
    [InlineData("28<8<Item>>", """{"type":"OptionalProperty","inner_type":"ArrayProperty","inner_of":{"type":"ArrayProperty","size":16,"inner_type":"StructProperty","inner_struct_type":"Item"}}""")]
    [InlineData("28<24<5,Enum(EColor:0)>>", """{"type":"OptionalProperty","inner_type":"MapProperty","inner_of":{"type":"MapProperty","size":80,"key_type":"NameProperty","value_type":"ByteProperty","value_enum":"EColor"}}""")]
    [InlineData("28<25<4>>", """{"type":"OptionalProperty","inner_type":"SetProperty","inner_of":{"type":"SetProperty","size":80,"elem_type":"ObjectProperty"}}""")]
    [InlineData("28<28<2>>", """{"type":"OptionalProperty","inner_type":"OptionalProperty","inner_of":{"type":"OptionalProperty","size":8,"inner_type":"IntProperty"}}""")]
    [InlineData("8<28<8<2>>>", """{"type":"ArrayProperty","inner_type":"OptionalProperty","inner_of":{"type":"OptionalProperty","size":16,"inner_type":"ArrayProperty","inner_of":{"type":"ArrayProperty","size":16,"inner_type":"IntProperty"}}}""")]
    [InlineData("24<5,28<2>>", """{"type":"MapProperty","key_type":"NameProperty","value_type":"OptionalProperty","value_of":{"type":"OptionalProperty","size":8,"inner_type":"IntProperty"}}""")]
    // An enum wider than a byte: the width a reader takes for each element.
    [InlineData("8<Enum(EFlags:19)>", """{"type":"ArrayProperty","inner_type":"EnumProperty","inner_enum":"EFlags","inner_of":{"type":"EnumProperty","size":4,"enum_name":"EFlags","enum_underlying":"UInt32Property"}}""")]
    [InlineData("25<Enum(EFlags:20)>", """{"type":"SetProperty","elem_type":"EnumProperty","elem_enum":"EFlags","elem_of":{"type":"EnumProperty","size":2,"enum_name":"EFlags"}}""")]
    [InlineData("24<Enum(EFlags:19),2>", """{"type":"MapProperty","key_type":"EnumProperty","key_enum":"EFlags","value_type":"IntProperty","key_of":{"type":"EnumProperty","size":4,"enum_name":"EFlags","enum_underlying":"UInt32Property"}}""")]
    // A DLL that says only what is inside: one more type follows, or nothing after it can be read.
    [InlineData("28<8<0>>", """{"type":"OptionalProperty","inner_type":"ArrayProperty"}""")]
    [InlineData("28<24<0,0>>", """{"type":"OptionalProperty","inner_type":"MapProperty"}""")]
    // The controls: one level, as it always was.
    [InlineData("8<Item>", """{"type":"ArrayProperty","inner_type":"StructProperty","inner_struct_type":"Item"}""")]
    [InlineData("8<Enum(EColor:0)>", """{"type":"ArrayProperty","inner_type":"EnumProperty","inner_enum":"EColor"}""")]
    public async Task AContainersInner_IsWrittenWhole_AndWhatFollowsItCanStillBeRead(string shape, string field)
    {
        var pipe = new MockPipeClient();
        var first = System.Text.Json.Nodes.JsonNode.Parse(field)!.AsObject();
        first["name"] = "First";
        pipe.SetHandler(_ => new System.Text.Json.Nodes.JsonObject
        {
            ["ok"] = true,
            ["class"] = new System.Text.Json.Nodes.JsonObject { ["name"] = "C", ["fields"] = new System.Text.Json.Nodes.JsonArray(first,
                new System.Text.Json.Nodes.JsonObject { ["name"] = "Next", ["type"] = "FloatProperty", ["offset"] = 0x100, ["size"] = 4 }) },
        });
        var cls = await new DumpService(pipe, new MockLoggingService(), UE5DumpUI.Core.IdentityCodePage.Instance)
            .WalkClassAsync("0x1", TestContext.Current.CancellationToken);

        var props = Assert.Single(UsmapFile.Parse(UsmapExportService.BuildUsmap([], [cls])).Structs).Props;

        Assert.Equal(new[] { ("First", shape), ("Next", "3") }, props.Select(p => (p.Name, p.Shape)));
    }

    // ---- [P1-ENUMNAMES] a .usmap with every enum empty says why ----

    [Fact]
    public void EnumCollectionNote_NamesAFailedLatchAndATruncation()
    {
        var failed = UsmapExportService.EnumCollectionNote(new EnumListResult
        {
            Enums = new() { new EnumDefinition { Name = "ENetRole" } },
            EnumNamesFailed = true,
        });
        Assert.Contains("enum member names are unavailable", failed, StringComparison.Ordinal);

        var cut = UsmapExportService.EnumCollectionNote(new EnumListResult { Enums = new(), Truncated = true });
        Assert.Contains("cut short", cut, StringComparison.Ordinal);
    }

    [Fact]
    public void EnumCollectionNote_AHealthyList_IsJustTheCount()
    {
        // The control: a healthy list says only its count.
        Assert.Equal("Collected 2 enums", UsmapExportService.EnumCollectionNote(
            new EnumListResult { Enums = new() { new EnumDefinition(), new EnumDefinition() } }));
    }

    // ---- the enum note reaches the final status, not only a progress line the next pipe round-trip overwrites ----

    private class EmptyObjectsStub : StubDumpService
    {
        public override Task<List<EnumDefinition>> ListEnumsAsync(CancellationToken ct = default)
            => Task.FromResult(new List<EnumDefinition>());

        public override Task<ObjectListResult> GetObjectListAsync(
            int offset, int limit, CancellationToken ct = default, bool includePath = false)
            => Task.FromResult(new ObjectListResult { Total = 0, Scanned = 0, Objects = new List<UObjectNode>() });
    }

    /// <summary>Re-implements the default interface member, so the export sees a FAILED latch.</summary>
    private sealed class FailedEnumNamesStub : EmptyObjectsStub, IDumpService
    {
        Task<EnumListResult> IDumpService.ListEnumsDetailedAsync(CancellationToken ct)
            => Task.FromResult(new EnumListResult { Enums = new(), EnumNamesFailed = true });
    }

    [Fact]
    public async Task GenerateUsmapAsync_KeepsTheEnumWarningForTheFinalStatus()
    {
        var warnings = new List<string>();

        await UsmapExportService.GenerateUsmapAsync(new FailedEnumNamesStub(),
            ct: TestContext.Current.CancellationToken, warnings: warnings);

        var w = Assert.Single(warnings);
        Assert.Contains("enum member names are unavailable", w, StringComparison.Ordinal);
    }

    /// <summary>Three classes, of which <see cref="Bad"/> cannot be walked.</summary>
    private sealed class UnreadableClassesStub : EmptyObjectsStub
    {
        public required string[] Bad { get; init; }
        public Exception Error { get; init; } = new InvalidOperationException("DLL error: walk failed");
        public Action? OnWalk { get; init; }
        public override Task<ObjectListResult> GetObjectListAsync(
            int offset, int limit, CancellationToken ct = default, bool includePath = false)
            => Task.FromResult(new ObjectListResult
            {
                Total = 3, Scanned = 3,
                Objects = offset > 0 ? new() : new()
                {
                    new UObjectNode { Address = "0x1000", Name = "A", ClassName = "Class" },
                    new UObjectNode { Address = "0x2000", Name = "B", ClassName = "Class" },
                    new UObjectNode { Address = "0x3000", Name = "C", ClassName = "Class" },
                },
            });
        public override Task<ClassInfoModel> WalkClassAsync(string addr, CancellationToken ct = default)
        {
            OnWalk?.Invoke();
            ct.ThrowIfCancellationRequested();
            return Bad.Contains(addr) ? throw Error : Task.FromResult(new ClassInfoModel { Name = "K" + addr });
        }
    }

    [Fact]
    public async Task GenerateUsmapAsync_ClassesItCouldNotRead_AreCountedInAWarning()
    {
        var warnings = new List<string>();

        var bytes = await UsmapExportService.GenerateUsmapAsync(
            new UnreadableClassesStub { Bad = new[] { "0x1000", "0x3000" } },
            ct: TestContext.Current.CancellationToken, warnings: warnings);

        Assert.NotEmpty(bytes);                          // the file is still written: one class out of three is in it
        var w = Assert.Single(warnings);
        Assert.Contains("2 of 3", w, StringComparison.Ordinal);
    }

    [Fact]
    public async Task GenerateUsmapAsync_EveryClassRead_LeavesNoWarning()
    {
        var warnings = new List<string>();

        await UsmapExportService.GenerateUsmapAsync(new UnreadableClassesStub { Bad = Array.Empty<string>() },
            ct: TestContext.Current.CancellationToken, warnings: warnings);

        Assert.Empty(warnings);
    }

    /// <summary>A lost connection is not a class that could not be read: every class after it would be "skipped" too. The
    /// pipe can go under a request, or between two of them, which only the next request then reports.</summary>
    [Theory]
    [MemberData(nameof(LostConnections))]
    public async Task ALostConnection_FailsEveryWholePoolExport(string export, bool betweenRequests)
    {
        Exception lost = betweenRequests ? new PipeNotConnectedException() : new IOException("Pipe disconnected");
        var dump = new UnreadableClassesStub { Bad = new[] { "0x2000" }, Error = lost };
        var ct = TestContext.Current.CancellationToken;

        var seen = await Assert.ThrowsAnyAsync<Exception>(() => export switch
        {
            "usmap" => UsmapExportService.GenerateUsmapAsync(dump, ct: ct),
            "sdk" => SdkExportService.GenerateFullSdkAsync(dump, ct: ct),
            _ => DumpAllService.GenerateAsync(dump, new EngineState(), new MemoryStream(),
                                              new DumpOptions(IncludeInstanceCounts: false), ct: ct),
        });

        Assert.Same(lost, seen);
    }

    public static TheoryData<string, bool> LostConnections()
    {
        var d = new TheoryData<string, bool>();
        foreach (var export in new[] { "usmap", "sdk", "dumpall" }) { d.Add(export, false); d.Add(export, true); }
        return d;
    }

    [Fact]
    public async Task GenerateUsmapAsync_ACancelDuringTheWalk_IsACancel_NotASkippedClass()
    {
        using var cts = new CancellationTokenSource();
        var dump = new UnreadableClassesStub { Bad = Array.Empty<string>(), OnWalk = cts.Cancel };

        await Assert.ThrowsAnyAsync<OperationCanceledException>(() => UsmapExportService.GenerateUsmapAsync(dump, ct: cts.Token));
    }

    [Fact]
    public async Task GenerateUsmapAsync_AHealthyEnumList_LeavesNoWarning()
    {
        var warnings = new List<string>();

        await UsmapExportService.GenerateUsmapAsync(new EmptyObjectsStub(),
            ct: TestContext.Current.CancellationToken, warnings: warnings);

        Assert.Empty(warnings);
    }

    // ---- [EXPORT-STATUS-LATE-PROGRESS]: a report still queued when the export finishes must not replace its final status ----
    // The race: the service's LAST report ("Generated USMAP (N bytes, N structs, N enums)") runs after the export's own
    // final status and hides it. It needs no real UI thread to reproduce: hold the queue still, finish, then let the
    // queued reports run.

    /// <summary>A status line whose UI-thread queue is held still: a report runs only when the test drains it.</summary>
    private static (StatusProgress Progress, List<Action> Queue, Func<string?> Status) HeldStatusLine()
    {
        var queue = new List<Action>();
        string? status = null;
        return (new StatusProgress(s => status = s, queue.Add), queue, () => status);
    }

    [Fact]
    public async Task ExportStatus_AReportStillQueuedAtCompletion_DoesNotReplaceTheFinalStatus()
    {
        var (progress, queue, status) = HeldStatusLine();

        // The real service, so the late report is the very one seen live: "Generated USMAP (...)".
        await UsmapExportService.GenerateUsmapAsync(new EmptyObjectsStub(), progress, TestContext.Current.CancellationToken);
        Assert.NotEmpty(queue);   // anti-vacuity: the export returned with its reports still queued, the live shape

        progress.Complete("USMAP exported");
        foreach (var run in queue) run();   // the UI thread gets round to them only now

        Assert.Equal("USMAP exported", status());
    }

    [Fact]
    public async Task ExportStatus_ReportsThatRunBeforeCompletion_StillReachTheStatusLine_InOrder()
    {
        // The control: the gate must not swallow live progress.
        var (progress, queue, status) = HeldStatusLine();
        await UsmapExportService.GenerateUsmapAsync(new EmptyObjectsStub(), progress, TestContext.Current.CancellationToken);

        var seen = new List<string?>();
        foreach (var run in queue) { run(); seen.Add(status()); }

        Assert.Equal("Collecting enums...", seen[0]);
        Assert.StartsWith("Generated USMAP (", seen[^1]);   // and this is the line the first test finds late
        progress.Complete("USMAP exported");
        Assert.Equal("USMAP exported", status());
    }

    [Fact]
    public void ExportStatus_AReportMadeAfterCompletion_IsDropped()
    {
        var (progress, queue, status) = HeldStatusLine();

        progress.Complete("Export failed");
        progress.Report("Walking classes... (50/7692)");
        foreach (var run in queue) run();

        Assert.Equal("Export failed", status());
    }

    /// <summary>[R7-D-02] A service that reports a record (Dump All's <c>DumpProgress</c>) goes through the same line:
    /// queued once, and dropped once the final status is set. Dump All's last report is "Done — N classes, M structs, E enums", made just
    /// before the service returns, and it must not replace the final status that carries the error count.</summary>
    [Fact]
    public void ExportStatus_AMappedRecordReport_IsQueuedOnceAndDroppedAfterCompletion()
    {
        var (progress, queue, status) = HeldStatusLine();
        IProgress<DumpProgress> sink = progress.For<DumpProgress>(p => $"{p.Phase} ({p.Done}/{p.Total})");

        sink.Report(new DumpProgress("Done \u2014 3 classes", 3, 3));
        Assert.Single(queue);        // queued, not applied inline
        Assert.Null(status());

        progress.Complete("Dumped 3 classes (57 errors)");
        foreach (var run in queue.ToList()) run();
        Assert.Equal("Dumped 3 classes (57 errors)", status());
    }

    /// <summary>[R7-D-02] The Dump Explorer parse: its reports go through the helper, the helper is completed as soon
    /// as the parse returns (before any other status is set), and each catch completes it too.</summary>
    [Fact]
    public void ExportStatus_DumpExplorerParse_CompletesTheHelperBeforeAnyOtherStatus()
    {
        var src = File.ReadAllText(NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/ViewModels/DumpExplorerViewModel.cs"))
            .Replace("\r\n", "\n");
        Assert.DoesNotContain("new Progress<", src);

        int start = src.IndexOf("public async Task LoadFromPathAsync(", StringComparison.Ordinal);
        Assert.True(start >= 0, "LoadFromPathAsync not found");
        int end = src.IndexOf("\n    }\n", start, StringComparison.Ordinal);
        var body = src[start..end];
        Assert.Contains("StatusProgress(", body);

        int call = body.IndexOf("DumpJsonlReader.ReadAsync(", StringComparison.Ordinal);
        Assert.True(call >= 0, "LoadFromPathAsync no longer calls DumpJsonlReader.ReadAsync");
        var afterParse = body[call..];
        int complete = afterParse.IndexOf("progress.Complete(", StringComparison.Ordinal);
        int bare = afterParse.IndexOf("StatusText =", StringComparison.Ordinal);
        Assert.True(complete >= 0 && (bare < 0 || complete < bare), "a status is set before the helper is completed");

        var catches = afterParse.Split("catch (")[1..];
        Assert.NotEmpty(catches);
        foreach (var c in catches)
        {
            var block = c.Split("finally")[0];
            Assert.Contains("progress.Complete(", block);
            Assert.DoesNotContain("StatusText =", block);
        }
    }

    /// <summary>
    /// The four Export actions keep to the helper's rule: no <c>Progress&lt;T&gt;</c> double post, and once the
    /// service holds the progress sink, no bare <c>StatusText =</c> (the catch blocks too, where a queued report can
    /// replace "Export failed" just as well) — each exit sets its status through <c>progress.Complete</c>.
    /// </summary>
    [Theory]
    [InlineData("ExportSymbolsAsync", "SymbolExportService.CollectSymbolsAsync(")]
    [InlineData("ExportFullSdkAsync", "SdkExportService.GenerateFullSdkAsync(")]
    [InlineData("ExportUsmapAsync", "UsmapExportService.GenerateUsmapAsync(")]
    [InlineData("ExportDumpAllAsync", "DumpAllService.GenerateAsync(")]   // [R7-D-02]
    public void ExportStatus_EachExportAction_SetsEveryStatusAfterItsServiceThroughTheHelper(string method, string serviceCall)
    {
        var src = File.ReadAllText(NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/ViewModels/MainWindowViewModel.cs"))
            .Replace("\r\n", "\n");
        Assert.DoesNotContain("new Progress<", src);   // [R7-D-02] any T: Progress<DumpProgress> double-posted too

        int start = src.IndexOf($"private async Task {method}(", StringComparison.Ordinal);
        Assert.True(start >= 0, $"{method} not found");
        int end = src.IndexOf("\n    }\n", start, StringComparison.Ordinal);
        Assert.True(end > start, $"end of {method} not found");
        var body = src[start..end];

        Assert.Contains("StatusProgress(", body);
        // An export replaces a file only once it is complete (ExportFileTests has the behaviour). Read as text: the
        // command's token is its own, so no test can stop its write half-way.
        Assert.DoesNotContain("File.WriteAll", body);
        int call = body.IndexOf(serviceCall, StringComparison.Ordinal);
        Assert.True(call >= 0, $"{method} no longer calls {serviceCall}");
        var afterService = body[call..];
        Assert.DoesNotContain("StatusText =", afterService);
        Assert.Equal(CountOf(afterService, "catch (") + 1, CountOf(afterService, "progress.Complete("));

        static int CountOf(string s, string needle)
        {
            int n = 0;
            for (int i = s.IndexOf(needle, StringComparison.Ordinal); i >= 0; i = s.IndexOf(needle, i + 1, StringComparison.Ordinal)) n++;
            return n;
        }
    }

    [Fact]
    public void EPropertyType_NewMembers_HaveCanonicalByteValues()
    {
        // Binary contract with CUE4Parse / UE4SS. Values MUST match the canonical
        // ordering in RE-UE4SS USMapGenerator/Generator.cpp and Dumper-7 Enums.h.
        Assert.Equal(28, (byte)UsmapExportService.EPropertyType.OptionalProperty);
        Assert.Equal(29, (byte)UsmapExportService.EPropertyType.Utf8StrProperty);
        Assert.Equal(30, (byte)UsmapExportService.EPropertyType.AnsiStrProperty);
    }

    [Fact]
    public void NameTable_GetOrAdd_DeduplicatesCorrectly()
    {
        var table = new UsmapExportService.NameTable();
        var idx1 = table.GetOrAdd("Hello");
        var idx2 = table.GetOrAdd("World");
        var idx3 = table.GetOrAdd("Hello"); // duplicate

        Assert.Equal(idx1, idx3); // Same index
        Assert.NotEqual(idx1, idx2);
        Assert.Equal(2, table.Count);
    }

    // --- Round-trip: a version stamp and a body that disagree fail here -----------

    [Fact]
    public void BuildUsmap_FullFile_RoundTripsWithNothingLeftOver()
    {
        // Every container shape in one file, so a width mistake anywhere shows up as a desync
        // rather than as a plausible-looking number.
        var structs = new List<ClassInfoModel>
        {
            new()
            {
                Name = "FEverything", SuperName = "UObject",
                Fields =
                [
                    new FieldInfoModel { Name = "Mode", TypeName = "EnumProperty", EnumName = "EGameMode" },
                    new FieldInfoModel { Name = "Where", TypeName = "StructProperty", StructType = "FVector" },
                    new FieldInfoModel { Name = "Items", TypeName = "ArrayProperty", InnerType = "StructProperty", InnerStructType = "FVector" },
                    new FieldInfoModel { Name = "Tags", TypeName = "SetProperty", ElemType = "NameProperty" },
                    new FieldInfoModel { Name = "Lookup", TypeName = "MapProperty", KeyType = "StrProperty", ValueType = "IntProperty" },
                    new FieldInfoModel { Name = "Maybe", TypeName = "OptionalProperty", InnerType = "StructProperty", InnerStructType = "FVector" },
                    new FieldInfoModel { Name = "Hp", TypeName = "IntProperty" },
                ],
            },
        };

        var f = UsmapFile.Parse(UsmapExportService.BuildUsmap(CreateTestEnums(), structs));

        var st = Assert.Single(f.Structs);
        Assert.Equal("UObject", st.Super);
        Assert.Equal(7, st.Props.Count);
    }

    [Fact]
    public void BuildUsmap_StaticArrayProperty_CountsEverySchemaSlot()
    {
        // A static C array (Foo[4]) occupies four schema slots but is ONE record. The two counts
        // in a struct header are therefore different numbers; emitting Fields.Count for both makes
        // a reader that walks slots disagree with the records it was handed.
        var structs = new List<ClassInfoModel>
        {
            new()
            {
                Name = "FArrays",
                Fields =
                [
                    new FieldInfoModel { Name = "Corners", TypeName = "IntProperty", ArrayDim = 4 },
                    new FieldInfoModel { Name = "Tail", TypeName = "IntProperty", ArrayDim = 1 },
                ],
            },
        };

        var f = UsmapFile.Parse(UsmapExportService.BuildUsmap([], structs));
        var st = Assert.Single(f.Structs);

        Assert.Equal(2, st.Props.Count);          // two records
        Assert.Equal(5, st.SlotCount);            // but five slots
        Assert.Equal(4, st.Props[0].ArrayDim);
        Assert.Equal(0, st.Props[0].SchemaIndex);
        Assert.Equal(4, st.Props[1].SchemaIndex); // the next slot after Corners[0..3]
    }

    [Fact]
    public void BuildUsmap_LargeEnum_IsNotTruncatedAt255()
    {
        // A uint8 member count would silently drop everything past 255 — a data loss on top
        // of the desync, and exactly what LargeEnums exists to prevent.
        var entries = new List<EnumEntryValue>();
        for (int i = 0; i < 300; i++)
            entries.Add(new EnumEntryValue { Value = i, Name = $"Member{i}" });

        var enums = new List<EnumDefinition> { new() { Name = "EBig", Entries = entries } };

        var f = UsmapFile.Parse(UsmapExportService.BuildUsmap(enums, []));

        Assert.Equal(300, Assert.Single(f.Enums).Members.Count);
    }

    [Fact]
    public void BuildUsmap_UnregisteredStructName_DoesNotWriteAnIndexPastTheTable()
    {
        // The name table's length is written once, up front. A struct/enum reference resolved
        // during the write pass and APPENDED would produce an index past the end of the table
        // the file had already declared. UsmapFile.Parse range-checks every name index, so this
        // test fails loudly on one.
        var structs = new List<ClassInfoModel>
        {
            new()
            {
                Name = "FHolder",
                Fields =
                [
                    // Map key/value struct names are NOT pre-registered by RegisterPropertyNames'
                    // sibling paths, so these exercise the fallback.
                    new FieldInfoModel { Name = "Lookup", TypeName = "MapProperty", KeyType = "StructProperty", ValueType = "StructProperty" },
                ],
            },
        };

        var f = UsmapFile.Parse(UsmapExportService.BuildUsmap([], structs));
        Assert.Single(f.Structs);
    }

    // ---- [A4-USMAP-ENUM-UNDERLYING] an enum's underlying type is its REAL width ----
    //
    // In unversioned cooked data an enum UPROPERTY is serialized as an integer of its own size, and CUE4Parse
    // takes that size from the mapping. Writing every EnumProperty with a Byte underlying type makes a
    // `: uint32` enum read 1 byte of 4 and misalign every later property of its object.

    [Theory]
    [InlineData(1, (byte)0)]    // ByteProperty
    [InlineData(2, (byte)20)]   // UInt16Property
    [InlineData(4, (byte)2)]    // IntProperty
    [InlineData(8, (byte)21)]   // Int64Property
    [InlineData(3, (byte)0)]    // no enum is 3 bytes: Byte, never the unmapped 0xFF
    public void BuildUsmap_EnumProperty_WritesTheUnderlyingTypeOfItsSize(int size, byte underlying)
    {
        var structs = new List<ClassInfoModel>
        {
            new()
            {
                Name = "FSpace",
                Fields = [ new FieldInfoModel { Name = "Space", TypeName = "EnumProperty", EnumName = "EGameMode", Offset = 0, Size = size } ],
            },
        };

        var f = UsmapFile.Parse(UsmapExportService.BuildUsmap(CreateTestEnums(), structs));

        var p = Assert.Single(Assert.Single(f.Structs).Props);
        Assert.Equal((byte)26, p.Type);
        Assert.Equal(underlying, p.Underlying);
        Assert.Equal("EGameMode", p.EnumName);
    }

    // ---- [VND9-DOC] a top-level EnumProperty whose UEnum did not read: the size's integer, named "None" ----
    //
    // The walker leaves EnumName and enum_underlying empty when the property's UEnum slot does not validate.
    // Dumper-7 writes [26][size-derived int]["None"] there and RE-UE4SS (23e089e4) the bare integer; this writer
    // follows Dumper-7 (the UsmapExportService header, point 3). Writing the bare
    // integer at the top level turns all three cases red (mutation-checked); the name half is also covered by
    // NameTable.IndexOf, which answers "None" for any unregistered name.

    [Theory]
    [InlineData(1, (byte)0)]    // ByteProperty
    [InlineData(4, (byte)2)]    // IntProperty
    [InlineData(8, (byte)21)]   // Int64Property
    public void BuildUsmap_EnumProperty_WithNoEnum_WritesNoneAtTheWidthOfItsSize(int size, byte underlying)
    {
        var structs = new List<ClassInfoModel>
        {
            new()
            {
                Name = "FSpace",
                Fields = [ new FieldInfoModel { Name = "Space", TypeName = "EnumProperty", EnumName = "", Offset = 0, Size = size } ],
            },
        };

        var f = UsmapFile.Parse(UsmapExportService.BuildUsmap(CreateTestEnums(), structs));

        var p = Assert.Single(Assert.Single(f.Structs).Props);
        Assert.Equal((byte)26, p.Type);
        Assert.Equal(underlying, p.Underlying);
        Assert.Equal("None", p.EnumName);
    }

    // ---- [USMAP-ENUM-SIGNEDNESS] the DLL's UnderlyingProp type carries the signedness the size cannot ----
    //
    // Both canonical writers write the UnderlyingProp's own type. From the size alone a `: int8` enum would come out
    // ByteProperty and a `: uint32` one IntProperty.

    [Theory]
    [InlineData("Int8Property", 1, (byte)23)]
    [InlineData("UInt32Property", 4, (byte)19)]
    [InlineData("Int16Property", 2, (byte)22)]
    [InlineData("UInt64Property", 8, (byte)18)]
    [InlineData("ByteProperty", 1, (byte)0)]
    public void BuildUsmap_EnumProperty_WritesTheUnderlyingTypeTheDllRead(string underlyingType, int size, byte underlying)
    {
        var structs = new List<ClassInfoModel>
        {
            new()
            {
                Name = "FSpace",
                Fields = [ new FieldInfoModel { Name = "Space", TypeName = "EnumProperty", EnumName = "EGameMode", EnumUnderlyingType = underlyingType, Offset = 0, Size = size } ],
            },
        };

        var f = UsmapFile.Parse(UsmapExportService.BuildUsmap(CreateTestEnums(), structs));

        Assert.Equal(underlying, Assert.Single(Assert.Single(f.Structs).Props).Underlying);
    }

    [Theory]
    [InlineData("Int64Property", 1, (byte)0)]   // its width disagrees with the size: the size wins
    [InlineData("FloatProperty", 4, (byte)2)]   // no enum is a float: the size wins
    [InlineData("Garbage", 2, (byte)20)]
    public void BuildUsmap_EnumProperty_FallsBackToTheSizeWhenTheUnderlyingTypeDisagrees(string underlyingType, int size, byte underlying)
    {
        // The width is what a consumer deserializes, and the size is measured on every field; a type name read from
        // one pointer that disagrees with it is the one to distrust.
        var structs = new List<ClassInfoModel>
        {
            new()
            {
                Name = "FSpace",
                Fields = [ new FieldInfoModel { Name = "Space", TypeName = "EnumProperty", EnumName = "EGameMode", EnumUnderlyingType = underlyingType, Offset = 0, Size = size } ],
            },
        };

        var f = UsmapFile.Parse(UsmapExportService.BuildUsmap(CreateTestEnums(), structs));

        Assert.Equal(underlying, Assert.Single(Assert.Single(f.Structs).Props).Underlying);
    }

    [Fact]
    public void BuildUsmap_ByteEnum_IsWrittenAsTheCanonicalEnumShape()
    {
        // Arm 3: a TEnumAsByte (a ByteProperty carrying an enum) written as a bare ByteProperty makes every
        // consumer show its number, not its name. Both canonical writers emit [26][0][enumName].
        var structs = new List<ClassInfoModel>
        {
            new()
            {
                Name = "FHolder",
                Fields = [ new FieldInfoModel { Name = "Mode", TypeName = "ByteProperty", EnumName = "EGameMode", Offset = 0, Size = 1 } ],
            },
        };

        var f = UsmapFile.Parse(UsmapExportService.BuildUsmap(CreateTestEnums(), structs));

        var p = Assert.Single(Assert.Single(f.Structs).Props);
        Assert.Equal((byte)26, p.Type);
        Assert.Equal((byte)0, p.Underlying);
        Assert.Equal("EGameMode", p.EnumName);
    }

    [Fact]
    public void BuildUsmap_PlainByte_StaysAByteProperty()
    {
        // The control: a ByteProperty with no enum is a plain byte.
        var structs = new List<ClassInfoModel>
        {
            new() { Name = "FHolder", Fields = [ new FieldInfoModel { Name = "Count", TypeName = "ByteProperty", Offset = 0, Size = 1 } ] },
        };

        var f = UsmapFile.Parse(UsmapExportService.BuildUsmap(CreateTestEnums(), structs));

        Assert.Equal((byte)0, Assert.Single(Assert.Single(f.Structs).Props).Type);
    }

    // ---- [USMAP-INHERITED-DUPES] ------------------------------------------------
    //
    // The DLL prepends the ENTIRE SuperStruct chain to ClassInfoModel.Fields. A writer that
    // emitted all of it AND the super pointer would make every child repeat its whole ancestry
    // and shift every own-property schema index by the size of that ancestry. A consumer decodes
    // an unversioned cooked object BY SCHEMA INDEX over the chain, so it would then land on a
    // different property -- most cooked exports would parse differently under our mapping than
    // under Dumper-7's.

    /// <summary>Two classes, one deriving from the other: the child must list ONLY its own
    /// properties, and its schema indices must restart at 0 — which is what the canonical writer
    /// does (vendor/Dumper-7/.../MappingGenerator.cpp restarts its index for every struct).</summary>
    [Fact]
    public void BuildUsmap_ChildWithAnExportedSuper_EmitsOnlyItsOwnProperties()
    {
        var f = UsmapFile.Parse(UsmapExportService.BuildUsmap([], InheritancePair()));

        var parent = f.Structs.Single(s => s.Name == "AParent");
        var child = f.Structs.Single(s => s.Name == "AChild");

        Assert.Null(parent.Super);
        Assert.Equal("AParent", child.Super);

        // The parent is untouched: it declares two properties and keeps them.
        Assert.Equal(new[] { "BaseA", "BaseB" }, parent.Props.Select(p => p.Name));

        // The child declares one -- not three (BaseA, BaseB and Own), with Own at schema index
        // 2 instead of 0.
        Assert.Equal(new[] { "Own" }, child.Props.Select(p => p.Name));
        Assert.Equal(new ushort[] { 0 }, child.Props.Select(p => p.SchemaIndex));

        // The slot count follows the records it actually wrote, not the flattened list.
        Assert.Equal(1, child.SlotCount);
    }

    /// <summary>⛔ The CONTROL, and it is the one that stops the split from losing data: when the
    /// super is NOT in the export, a reader has nowhere to walk to, so the flattened list must be
    /// kept. Dropping it there would turn over-reporting into a silent data loss.</summary>
    [Fact]
    public void BuildUsmap_SuperMissingFromTheExport_KeepsTheFlattenedList()
    {
        // Same child, but the parent is not exported alongside it.
        var orphan = InheritancePair().Where(c => c.Name == "AChild").ToList();

        var f = UsmapFile.Parse(UsmapExportService.BuildUsmap([], orphan));

        var child = Assert.Single(f.Structs);
        Assert.Equal(new[] { "BaseA", "BaseB", "Own" }, child.Props.Select(p => p.Name));
        Assert.Equal(new ushort[] { 0, 1, 2 }, child.Props.Select(p => p.SchemaIndex));
    }

    // [LEAD-USMAP-UDS-SHADOW] A .usmap names a struct's super BY NAME, and CUE4Parse keeps one struct per name
    // (`structs[s.Name] = s`, case-insensitive: the last one wins) and resolves Super by name. UE 5 gives every
    // AnimBlueprint's generated constant-data struct the same name, and a child AnimBP's derives from its parent's:
    // DumperTest 5.1's export wrote one with super = its own name and 0 records, a by-name self-cycle on which
    // CUE4Parse's CountProperties never ends. A super a name-keyed reader cannot reach is written as none, with the
    // whole chain kept -- what the export already does for a super that is missing from the file.

    private static ClassInfoModel ChainChild(string name, string superName) => new()
    {
        Name = name, SuperName = superName, SuperPropertiesSize = 8, OwnPropertiesStart = 8, PropertiesSize = 12,
        Fields =
        [
            new FieldInfoModel { Name = "BaseA", TypeName = "IntProperty", Offset = 0, Size = 4 },
            new FieldInfoModel { Name = "BaseB", TypeName = "IntProperty", Offset = 4, Size = 4 },
            new FieldInfoModel { Name = "Own", TypeName = "IntProperty", Offset = 8, Size = 4 },
        ],
    };

    private static ClassInfoModel ChainBase(string name) => new()
    {
        Name = name, PropertiesSize = 8,
        Fields =
        [
            new FieldInfoModel { Name = "BaseA", TypeName = "IntProperty", Offset = 0, Size = 4 },
            new FieldInfoModel { Name = "BaseB", TypeName = "IntProperty", Offset = 4, Size = 4 },
        ],
    };

    [Fact]
    public void BuildUsmap_ASuperNamedLikeTheStructItself_IsWrittenAsNone_AndTheChainIsKept()
    {
        const string N = "AnimBlueprintGeneratedConstantData";
        var f = UsmapFile.Parse(UsmapExportService.BuildUsmap([], [ChainBase(N), ChainChild(N, N)]));

        var child = f.Structs[1];
        Assert.Equal(N, child.Name);
        Assert.Null(child.Super);
        Assert.Equal(new[] { "BaseA", "BaseB", "Own" }, child.Props.Select(p => p.Name));
    }

    [Fact]
    public void BuildUsmap_ASuperWhoseNameTwoStructsShare_IsWrittenAsNone_AndTheChainIsKept()
    {
        var f = UsmapFile.Parse(UsmapExportService.BuildUsmap([],
            [ChainBase("FShared"), ChainBase("fshared"), ChainChild("FChild", "FShared")]));

        var child = f.Structs.Single(s => s.Name == "FChild");
        Assert.Null(child.Super);
        Assert.Equal(new[] { "BaseA", "BaseB", "Own" }, child.Props.Select(p => p.Name));
    }

    /// <summary>⚠ An EMPTY base reports PropertiesSize 1 while empty-base optimisation puts the
    /// derived struct's first member at offset 0, so the super's size is one too HIGH to use as a
    /// floor. OwnPropertiesStart is what lowers it — see Core/PropertyOwnership.</summary>
    [Fact]
    public void BuildUsmap_EmptyBase_KeepsTheDerivedMemberAtOffsetZero()
    {
        var structs = new List<ClassInfoModel>
        {
            new() { Name = "FEmptyBase", PropertiesSize = 1 },
            new()
            {
                Name = "FDerived", SuperName = "FEmptyBase",
                SuperPropertiesSize = 1,     // UE reports 1 for an empty USTRUCT
                OwnPropertiesStart = 0,      // ...but EBO really put the member at 0
                PropertiesSize = 4,
                Fields = [ new FieldInfoModel { Name = "Value", TypeName = "IntProperty", Offset = 0, Size = 4 } ],
            },
        };

        var f = UsmapFile.Parse(UsmapExportService.BuildUsmap([], structs));

        var derived = f.Structs.Single(s => s.Name == "FDerived");
        Assert.Equal(new[] { "Value" }, derived.Props.Select(p => p.Name));
    }

    /// <summary>⚠ A negative OwnPropertiesStart means NO INFORMATION, and must not enter the
    /// comparison: folding -1 in re-emits the whole inherited chain.</summary>
    [Fact]
    public void BuildUsmap_NoOwnPropertiesStart_StillSplitsOnTheSuperSize()
    {
        var structs = InheritancePair();
        structs[1] = new ClassInfoModel
        {
            Name = "AChild", SuperName = "AParent",
            SuperPropertiesSize = 8, OwnPropertiesStart = -1, PropertiesSize = 12,
            Fields = structs[1].Fields,
        };

        var f = UsmapFile.Parse(UsmapExportService.BuildUsmap([], structs));

        Assert.Equal(new[] { "Own" }, f.Structs.Single(s => s.Name == "AChild").Props.Select(p => p.Name));
    }

    /// <summary>Packed bitfield bools all arrive at the SAME offset, and the DLL sorts its field
    /// list with a non-stable std::sort on offset alone (Ubel.cpp), so their order on the wire is
    /// arbitrary. The engine's schema order is declaration order, which for a packed byte is
    /// ascending bit position — so the writer orders ties by FieldMask rather than trusting the
    /// order it was handed.</summary>
    [Fact]
    public void BuildUsmap_PackedBools_AreOrderedByBitPositionNotByArrivalOrder()
    {
        var structs = new List<ClassInfoModel>
        {
            new()
            {
                Name = "FFlags", PropertiesSize = 1,
                Fields =
                [
                    // deliberately handed over out of order
                    new FieldInfoModel { Name = "bThird",  TypeName = "BoolProperty", Offset = 0, Size = 1, BoolFieldMask = 0x04 },
                    new FieldInfoModel { Name = "bFirst",  TypeName = "BoolProperty", Offset = 0, Size = 1, BoolFieldMask = 0x01 },
                    new FieldInfoModel { Name = "bSecond", TypeName = "BoolProperty", Offset = 0, Size = 1, BoolFieldMask = 0x02 },
                ],
            },
        };

        var f = UsmapFile.Parse(UsmapExportService.BuildUsmap([], structs));

        Assert.Equal(new[] { "bFirst", "bSecond", "bThird" },
                     Assert.Single(f.Structs).Props.Select(p => p.Name));
    }

    // ---- [USMAP-ENUM-NAME-QUALIFIED] --------------------------------------------
    //
    // UE stores an `enum class`'s entries FULLY QUALIFIED. Passed through, they make a consumer
    // that qualifies them again print the name twice; the canonical writer writes them bare.

    [Fact]
    public void BuildUsmap_ScopedEnumMembers_AreWrittenBare()
    {
        var enums = new List<EnumDefinition>
        {
            new()
            {
                Name = "EAngularDriveMode",
                Entries =
                [
                    new EnumEntryValue { Name = "EAngularDriveMode::SLERP", Value = 0 },
                    new EnumEntryValue { Name = "EAngularDriveMode::TwistAndSwing", Value = 1 },
                    new EnumEntryValue { Name = "EAngularDriveMode::EAngularDriveMode_MAX", Value = 2 },
                ],
            },
        };

        var f = UsmapFile.Parse(UsmapExportService.BuildUsmap(enums, []));

        var e = Assert.Single(f.Enums);
        Assert.Equal("EAngularDriveMode", e.Name);
        // The underscore tail survives: only the "::" separator is removed.
        Assert.Equal(new[] { "SLERP", "TwistAndSwing", "EAngularDriveMode_MAX" },
                     e.Members.Select(m => m.Name));
    }

    /// <summary>⭐ The CONTROL. An unscoped `enum` already arrives bare and must be untouched --
    /// EBlendMode's entries read BLEND_Opaque in both writers. A blanket "strip everything before
    /// the last ::" would pass the test above and break nothing visible there, so this is what
    /// stops the stripping from being written that way.</summary>
    [Fact]
    public void BuildUsmap_UnscopedEnumMembers_AreLeftAlone()
    {
        var enums = new List<EnumDefinition>
        {
            new()
            {
                Name = "EBlendMode",
                Entries =
                [
                    new EnumEntryValue { Name = "BLEND_Opaque", Value = 0 },
                    new EnumEntryValue { Name = "BLEND_Masked", Value = 1 },
                ],
            },
        };

        var f = UsmapFile.Parse(UsmapExportService.BuildUsmap(enums, []));

        Assert.Equal(new[] { "BLEND_Opaque", "BLEND_Masked" },
                     Assert.Single(f.Enums).Members.Select(m => m.Name));
    }

    /// <summary>⭐ The other control: a member whose prefix is a DIFFERENT enum's name is not this
    /// enum's qualification, so it stays. Only an exact `<ThisEnum>::` prefix is removed.</summary>
    [Fact]
    public void BuildUsmap_MemberPrefixedWithAnotherEnumName_IsLeftAlone()
    {
        var enums = new List<EnumDefinition>
        {
            new()
            {
                Name = "EOuter",
                Entries = [ new EnumEntryValue { Name = "EInner::Value", Value = 0 } ],
            },
        };

        var f = UsmapFile.Parse(UsmapExportService.BuildUsmap(enums, []));

        Assert.Equal("EInner::Value", Assert.Single(Assert.Single(f.Enums).Members).Name);
    }

    /// <summary>A parent with two properties at 0 and 4, and a child adding one at 8.</summary>
    private static List<ClassInfoModel> InheritancePair() =>
    [
        new()
        {
            Name = "AParent", PropertiesSize = 8,
            Fields =
            [
                new FieldInfoModel { Name = "BaseA", TypeName = "IntProperty", Offset = 0, Size = 4 },
                new FieldInfoModel { Name = "BaseB", TypeName = "IntProperty", Offset = 4, Size = 4 },
            ],
        },
        new()
        {
            Name = "AChild", SuperName = "AParent",
            SuperPropertiesSize = 8, OwnPropertiesStart = 8, PropertiesSize = 12,
            // the DLL prepends the whole chain, so the child arrives carrying all three
            Fields =
            [
                new FieldInfoModel { Name = "BaseA", TypeName = "IntProperty", Offset = 0, Size = 4 },
                new FieldInfoModel { Name = "BaseB", TypeName = "IntProperty", Offset = 4, Size = 4 },
                new FieldInfoModel { Name = "Own",   TypeName = "IntProperty", Offset = 8, Size = 4 },
            ],
        },
    ];
}

// ---- USMAP round-trip reader -------------------------------------------------
//
// A version stamp and a body that disagree make the file unopenable to every consumer, and a test
// that skips a hardcoded header and reads the fields at the widths the WRITER happens to use
// encodes such a bug rather than checking it.
//
// This reader parses the file the way a consumer does, at the widths the canonical writers define
// (vendor/RE-UE4SS/UE4SS/src/USMapGenerator/Generator.cpp and vendor/Dumper-7/.../
// MappingGenerator.cpp). Its most valuable assertion is not any single field: it is that the
// stream is FULLY CONSUMED. A leftover or missing byte anywhere — a width, a count, a forgotten
// field — surfaces as a desync here, which a writer-shaped test cannot see.
internal sealed class UsmapFile
{
    internal sealed record UsmapEnum(string Name, List<(long Value, string Name)> Members);
    internal sealed record UsmapProp(ushort SchemaIndex, byte ArrayDim, string Name,
        byte Type = 0, byte Underlying = 0xFF, string? EnumName = null, string Shape = "");
    internal sealed record UsmapStruct(string Name, string? Super, ushort SlotCount, List<UsmapProp> Props);

    public byte Version;
    public int HasVersionInfo;
    public byte Compression;
    public uint CompressedSize;
    public uint DecompressedSize;
    public List<string> Names = new();
    public List<UsmapEnum> Enums = new();
    public List<UsmapStruct> Structs = new();

    public static UsmapFile Parse(byte[] bytes)
    {
        var f = new UsmapFile();
        using var ms = new MemoryStream(bytes);
        using var r = new BinaryReader(ms);

        var magic = r.ReadUInt16();
        Assert.Equal(0x30C4, magic);

        f.Version = r.ReadByte();
        // version >= PackageVersioning(1) => an int32 bHasVersionInfo is mandatory here.
        Assert.True(f.Version >= 1, "version must be >= 1 for this layout");
        f.HasVersionInfo = r.ReadInt32();
        Assert.Equal(0, f.HasVersionInfo);   // we never emit UE4/UE5 version blocks
        f.Compression = r.ReadByte();
        f.CompressedSize = r.ReadUInt32();
        f.DecompressedSize = r.ReadUInt32();

        // Uncompressed: both sizes describe the same payload, and it is the rest of the file.
        Assert.Equal(f.CompressedSize, f.DecompressedSize);
        Assert.Equal(bytes.Length - ms.Position, f.CompressedSize);

        var nameCount = r.ReadUInt32();
        for (uint i = 0; i < nameCount; i++)
        {
            var len = r.ReadUInt16();               // LongFName: uint16 length
            f.Names.Add(System.Text.Encoding.UTF8.GetString(r.ReadBytes(len)));
        }

        string NameAt(int idx)
        {
            Assert.InRange(idx, 0, f.Names.Count - 1);   // catches an index past the table
            return f.Names[idx];
        }

        var enumCount = r.ReadUInt32();
        for (uint i = 0; i < enumCount; i++)
        {
            var enumName = NameAt(r.ReadInt32());
            var members = new List<(long, string)>();
            var memberCount = r.ReadUInt16();       // LargeEnums: uint16, not uint8
            for (int m = 0; m < memberCount; m++)
            {
                var value = r.ReadInt64();          // ExplicitEnumValues
                members.Add((value, NameAt(r.ReadInt32())));
            }
            f.Enums.Add(new UsmapEnum(enumName, members));
        }

        // As every reader of the format does: a container's inner is a whole type of its own, however deep, and so is
        // an enum's underlying type -- skipping that as ONE byte would hide what was written there.
        // [A4-USMAP-ENUM-UNDERLYING] [USMAP-NESTED-CONTAINER-2026-12-30]
        (byte Type, byte Underlying, string? EnumName, string Shape) ReadPropertyType()
        {
            var t = r.ReadByte();
            switch (t)
            {
                case 26:
                {
                    var u = ReadPropertyType();
                    var e = NameAt(r.ReadInt32());
                    return (t, u.Type, e, $"Enum({e}:{u.Shape})");
                }
                case 9: return (t, 0xFF, null, NameAt(r.ReadInt32()));                  // StructProperty -> its name
                case 8:                                                                 // Array, Set, Optional
                case 25:
                case 28: return (t, 0xFF, null, $"{t}<{ReadPropertyType().Shape}>");
                case 24: return (t, 0xFF, null, $"24<{ReadPropertyType().Shape},{ReadPropertyType().Shape}>");
            }
            return (t, 0xFF, null, t.ToString(System.Globalization.CultureInfo.InvariantCulture));
        }

        var structCount = r.ReadUInt32();
        for (uint i = 0; i < structCount; i++)
        {
            var name = NameAt(r.ReadInt32());
            var superIdx = r.ReadInt32();
            string? super = superIdx >= 0 ? NameAt(superIdx) : null;

            var slotCount = r.ReadUInt16();      // sum of ArrayDim
            var recordCount = r.ReadUInt16();    // number of records that follow

            var props = new List<UsmapProp>();
            for (int p = 0; p < recordCount; p++)
            {
                var schemaIdx = r.ReadUInt16();
                var arrayDim = r.ReadByte();     // ONE byte
                var propName = NameAt(r.ReadInt32());
                var (type, underlying, enumName, shape) = ReadPropertyType();
                props.Add(new UsmapProp(schemaIdx, arrayDim, propName, type, underlying, enumName, shape));
            }
            f.Structs.Add(new UsmapStruct(name, super, slotCount, props));
        }

        // The assertion that makes this reader worth having.
        Assert.Equal(bytes.Length, ms.Position);
        return f;
    }
}
