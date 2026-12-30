using System.Text;
using System.Text.RegularExpressions;
using UE5DumpUI.Models;
using UE5DumpUI.Services;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// The exported SDK header must be valid C++.
///
/// <para>An array extent baked into the TYPE (<c>uint8_t[0x40] CellBounds;</c>) is a syntax error.
/// The padding emitter writes the well-formed <c>uint8_t Pad_0000[0x0028];</c>; the shapes at risk
/// are the fallbacks for <c>OptionalProperty</c> and an unresolved <c>StructProperty</c>.
/// <c>CellBounds</c> is an engine (World Partition) property, so a real export reaches them, not
/// only a sample.</para>
///
/// <para>Emitter unit tests cover only the field types they name, and a generated header is only
/// ever READ in this repo's checks, never compiled. <see cref="EveryMemberDeclaratorIsWellFormed"/>
/// is the general oracle — it walks every emitted member and rejects an extent that appears before
/// the identifier, whatever produced it — and it also writes the compile-smoke artifact that
/// <c>tools/verify/compile_sdk_header.py</c> feeds to a real compiler.</para>
/// </summary>
public class SdkHeaderDeclaratorTests
{
    // ------------------------------------------------------------------
    // The two fallback paths, at the level the defect actually shows:
    // the emitted declaration, not the type string in isolation.
    // ------------------------------------------------------------------

    [Fact]
    public void OptionalProperty_EmitsExtentAfterTheIdentifier()
    {
        // A real engine field of that shape: FWorldPartitionCellBounds is a
        // TOptional UPROPERTY, so the DLL reports OptionalProperty and no struct type.
        var classInfo = new ClassInfoModel
        {
            Name = "UWorldPartitionRuntimeCell",
            SuperName = "",
            PropertiesSize = 0xC8,
            Fields =
            {
                new FieldInfoModel { Name = "CellBounds", TypeName = "OptionalProperty", Offset = 0x88, Size = 0x40 },
            },
        };

        var header = SdkExportService.GenerateClassHeaderFromSchema(classInfo);

        Assert.Contains("uint8_t CellBounds[0x40];", header);
        Assert.DoesNotContain("uint8_t[0x40] CellBounds", header);
    }

    [Fact]
    public void OptionalProperty_FromTheLiveWalkerPath_EmitsExtentAfterTheIdentifier()
    {
        // LiveFieldValue is a second, independent metadata shape feeding the same emitter — the
        // schema path passing is not evidence about this one.
        var fields = new List<LiveFieldValue>
        {
            new() { Name = "Opt_Int_Set", TypeName = "OptionalProperty", Offset = 0x608, Size = 8 },
        };

        var header = SdkExportService.GenerateClassHeader("ADumperTestActor", "", 0x610, fields);

        Assert.Contains("uint8_t Opt_Int_Set[0x8];", header);
        Assert.DoesNotContain("uint8_t[0x8] Opt_Int_Set", header);
    }

    [Fact]
    public void UnresolvedStructProperty_EmitsExtentAfterTheIdentifier()
    {
        // A StructProperty whose UScriptStruct the DLL could not name falls through the same
        // raw-byte route. It is a distinct branch from the `_ =>` default above.
        var classInfo = new ClassInfoModel
        {
            Name = "FMysteryHolder",
            SuperName = "",
            PropertiesSize = 0x10,
            Fields =
            {
                new FieldInfoModel { Name = "Blob", TypeName = "StructProperty", Offset = 0, Size = 0xC },
            },
        };

        var header = SdkExportService.GenerateClassHeaderFromSchema(classInfo);

        Assert.Contains("uint8_t Blob[0xC];", header);
        Assert.DoesNotContain("uint8_t[0xC] Blob", header);
    }

    [Fact]
    public void ZeroSizedRawFallback_DoesNotEmitAZeroLengthArray()
    {
        // `uint8_t Name[0x0];` is rejected by MSVC (C2466), which would reproduce the very failure
        // this file guards against. A byte is the smallest thing C++ can express here.
        var classInfo = new ClassInfoModel
        {
            Name = "FDegenerate",
            SuperName = "",
            PropertiesSize = 1,
            Fields =
            {
                new FieldInfoModel { Name = "Nothing", TypeName = "OptionalProperty", Offset = 0, Size = 0 },
            },
        };

        var header = SdkExportService.GenerateClassHeaderFromSchema(classInfo);

        Assert.DoesNotContain("[0x0]", header);
        Assert.Contains("uint8_t Nothing[0x1];", header);
    }

    // ------------------------------------------------------------------
    // [FIXED-ARRAY-REST-2026-12-23] A C array property: one declaration of every value.
    // ------------------------------------------------------------------

    [Fact]
    public void AnArrayProperty_IsDeclaredWithItsCount_OnBothPaths()
    {
        var schema = SdkExportService.GenerateClassHeaderFromSchema(new ClassInfoModel
        {
            Name = "AThing", SuperName = "", PropertiesSize = 0x68,
            Fields =
            {
                new FieldInfoModel { Name = "Stats", TypeName = "FloatProperty", Offset = 0, Size = 4, ArrayDim = 5 },
                new FieldInfoModel { Name = "Corners", TypeName = "StructProperty", StructType = "FVector", Offset = 0x18, Size = 0x18, ArrayDim = 2 },
                new FieldInfoModel { Name = "Maybe", TypeName = "OptionalProperty", Offset = 0x48, Size = 8, ArrayDim = 3 },
                new FieldInfoModel { Name = "One", TypeName = "FloatProperty", Offset = 0x60, Size = 4, ArrayDim = 1 },
            },
        });
        var live = SdkExportService.GenerateClassHeader("AThing", "", 0x68, new List<LiveFieldValue>
        {
            new() { Name = "Stats", TypeName = "FloatProperty", Offset = 0, Size = 4, FixedCount = 5 },
            new() { Name = "Corners", TypeName = "StructProperty", StructTypeName = "FVector", Offset = 0x18, Size = 0x18, FixedCount = 2 },
            new() { Name = "Maybe", TypeName = "OptionalProperty", Offset = 0x48, Size = 8, FixedCount = 3 },
            new() { Name = "One", TypeName = "FloatProperty", Offset = 0x60, Size = 4 },
        });
        foreach (var header in new[] { schema, live })
        {
            Assert.Contains("float Stats[0x5]; // 0x0000 (0x0014) FloatProperty", header);
            Assert.Contains("struct FVector Corners[0x2]; // 0x0018 (0x0030) StructProperty", header);
            Assert.Contains("uint8_t Maybe[0x3][0x8]; // 0x0048 (0x0018) OptionalProperty", header);
            Assert.Contains("float One;", header);
            Assert.Contains("uint8_t Pad_0014[0x0004]", header);   // the alignment gap, not values 1 to 4
            Assert.Contains("uint8_t Pad_0064[0x0004]", header);
            Assert.Equal(2, header.Split("PADDING").Length - 1);
        }
    }

    // ------------------------------------------------------------------
    // Negative controls — the paths that resolve plainly must not move.
    // ------------------------------------------------------------------

    [Fact]
    public void ResolvedStructProperty_IsStillAPlainNamedMember()
    {
        var classInfo = new ClassInfoModel
        {
            Name = "AThing",
            SuperName = "",
            PropertiesSize = 0x18,
            Fields =
            {
                new FieldInfoModel { Name = "Location", TypeName = "StructProperty", StructType = "FVector", Offset = 0, Size = 0x18 },
            },
        };

        var header = SdkExportService.GenerateClassHeaderFromSchema(classInfo);

        Assert.Contains("struct FVector Location;", header);
        Assert.DoesNotContain("uint8_t Location", header);
    }

    [Fact]
    public void PaddingDeclarationsAreByteIdenticalToBeforeTheFix()
    {
        // Padding declarations are the correct model the other declarators follow, so a change
        // here would mean a declarator change went the wrong way.
        var fields = new List<LiveFieldValue>
        {
            new() { Name = "Health", TypeName = "FloatProperty", Offset = 0x100, Size = 4 },
            new() { Name = "MaxHealth", TypeName = "FloatProperty", Offset = 0x110, Size = 4 },
        };

        var header = SdkExportService.GenerateClassHeader("AMyActor", "AActor", 0x120, fields);

        Assert.Contains("uint8_t Pad_0104[0x000C]; // 0x0104 (0x000C) PADDING", header);
        Assert.Contains("float Health; // 0x0100 (0x0004) FloatProperty", header);
    }

    [Fact]
    public void BitfieldRunIsUnaffected()
    {
        var fields = new List<LiveFieldValue>
        {
            new() { Name = "bFlagA", TypeName = "BoolProperty", Offset = 0x10, Size = 1, BoolFieldMask = 0x01 },
            new() { Name = "bFlagB", TypeName = "BoolProperty", Offset = 0x10, Size = 1, BoolFieldMask = 0x02 },
        };

        var header = SdkExportService.GenerateClassHeader("AActor", "", 0x18, fields);

        Assert.Contains("uint8_t bFlagA : 1;", header);
        Assert.Contains("uint8_t bFlagB : 1;", header);
    }

    // ------------------------------------------------------------------
    // The general oracle + the compile-smoke artifact.
    // ------------------------------------------------------------------

    /// <summary>
    /// A member line, minus its trailing comment, must parse as `TYPE NAME` or `TYPE NAME[0xN]`.
    /// The broken form `uint8_t[0x40] CellBounds` also matches this shape, which is why the type
    /// half is separately required to carry no '[' — that single rule is the whole defect.
    /// </summary>
    private static readonly Regex MemberRe = new(
        @"^(?<type>.+?)\s+(?<name>[A-Za-z_][A-Za-z0-9_]*)(?<arr>(\[0x[0-9A-Fa-f]+\])*)$",
        RegexOptions.CultureInvariant);

    private static List<string> BadDeclarators(string header)
    {
        var bad = new List<string>();
        foreach (var raw in header.Split('\n'))
        {
            var line = raw.TrimEnd('\r');
            if (!line.StartsWith("    ", StringComparison.Ordinal)) continue;

            int semi = line.IndexOf(';');
            if (semi < 0) continue;

            var decl = line.Substring(4, semi - 4).Trim();
            if (decl.Length == 0) { bad.Add(line); continue; }

            // `uint8_t bX : 1` / `uint8_t : 3` — bitfields have their own grammar.
            int colon = decl.IndexOf(':');
            if (colon >= 0)
            {
                var width = decl[(colon + 1)..].Trim();
                if (!int.TryParse(width, out int bits) || bits < 1 || bits > 8) bad.Add(line);
                continue;
            }

            var m = MemberRe.Match(decl);
            if (!m.Success || m.Groups["type"].Value.Contains('[')) bad.Add(line);
        }
        return bad;
    }

    [Fact]
    public void EveryMemberDeclaratorIsWellFormed()
    {
        var header = BuildSmokeHeader();

        var bad = BadDeclarators(header);
        Assert.True(bad.Count == 0,
            "Malformed C++ declarations in the generated header:\n  " + string.Join("\n  ", bad));

        // The oracle must be able to fail, or it proves nothing (working-lessons §1).
        var sabotaged = header.Replace("uint8_t CellBounds[0x40];", "uint8_t[0x40] CellBounds;");
        Assert.NotEqual(header, sabotaged);            // the fixture really does contain that line
        Assert.Single(BadDeclarators(sabotaged));
    }

    [Fact]
    public void WritesTheCompileSmokeArtifact()
    {
        // Best effort: the assertion above is what gates the build. This drops a self-contained
        // translation unit for tools/verify/compile_sdk_header.py, which is the only thing in the
        // repo that puts a generated header in front of a real compiler. The rig fails loudly if
        // the file is missing or older than the emitter, so a silent no-write cannot pass as a run.
        var root = FindRepoRoot();
        if (root is null) return;

        var path = Path.Combine(root, "out", "sdk-smoke", "sdk_smoke.cpp");
        try
        {
            Directory.CreateDirectory(Path.GetDirectoryName(path)!);
            File.WriteAllText(path, CompileUnitPrelude + BuildSmokeHeader(), new UTF8Encoding(false));
        }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException)
        {
            // A read-only or sandboxed checkout must not turn a convenience artifact into a red
            // test. Nothing downstream can mistake this for a pass: the rig treats a missing OR
            // stale artifact as a hard failure.
            return;
        }

        Assert.True(File.Exists(path));
    }

    /// <summary>
    /// One header exercising every emitter branch a real export hits: both raw-byte fallbacks,
    /// a resolved struct, containers, pointers, an enum, a packed bitfield run, a native bool,
    /// interior padding and tail padding — through BOTH entry points (schema and live).
    /// </summary>
    private static string BuildSmokeHeader()
    {
        var schema = new ClassInfoModel
        {
            Name = "ASdkSmokeActor",
            FullPath = "/Script/SdkSmoke.SdkSmokeActor",
            SuperName = "AActor",
            PropertiesSize = 0x140,
            Fields =
            {
                new FieldInfoModel { Name = "Health", TypeName = "FloatProperty", Offset = 0x00, Size = 4 },
                new FieldInfoModel { Name = "Level", TypeName = "IntProperty", Offset = 0x04, Size = 4 },
                // 0x08..0x0F is a gap → interior padding
                new FieldInfoModel { Name = "Location", TypeName = "StructProperty", StructType = "FVector", Offset = 0x10, Size = 0x18 },
                new FieldInfoModel { Name = "CellBounds", TypeName = "OptionalProperty", Offset = 0x28, Size = 0x40 },
                new FieldInfoModel { Name = "Blob", TypeName = "StructProperty", Offset = 0x68, Size = 0xC },
                new FieldInfoModel { Name = "Tag", TypeName = "NameProperty", Offset = 0x78, Size = 8 },
                new FieldInfoModel { Name = "Label", TypeName = "StrProperty", Offset = 0x80, Size = 0x10 },
                new FieldInfoModel { Name = "Owner", TypeName = "ObjectProperty", ObjClassName = "APlayerController", Offset = 0x90, Size = 8 },
                new FieldInfoModel { Name = "SpawnClass", TypeName = "ClassProperty", ObjClassName = "Class", MetaClassName = "AActor", Offset = 0x98, Size = 8 },
                new FieldInfoModel { Name = "Watched", TypeName = "WeakObjectProperty", ObjClassName = "AActor", Offset = 0xA0, Size = 8 },
                new FieldInfoModel
                {
                    Name = "OwnedComponents", TypeName = "ArrayProperty",
                    InnerType = "ObjectProperty", InnerObjClass = "UActorComponent",
                    Offset = 0xA8, Size = 0x10,
                },
                new FieldInfoModel
                {
                    Name = "Scores", TypeName = "MapProperty",
                    KeyType = "StrProperty", ValueType = "IntProperty",
                    Offset = 0xB8, Size = 0x50,
                },
                new FieldInfoModel { Name = "MoveMode", TypeName = "EnumProperty", EnumName = "EMovementMode", Offset = 0x108, Size = 1 },
                new FieldInfoModel { Name = "bFlagA", TypeName = "BoolProperty", Offset = 0x109, Size = 1, BoolFieldMask = 0x01 },
                new FieldInfoModel { Name = "bFlagB", TypeName = "BoolProperty", Offset = 0x109, Size = 1, BoolFieldMask = 0x04 },
                new FieldInfoModel { Name = "bPlainBool", TypeName = "BoolProperty", Offset = 0x10A, Size = 1, BoolFieldMask = 0xFF },
                new FieldInfoModel { Name = "Stats", TypeName = "FloatProperty", Offset = 0x10C, Size = 4, ArrayDim = 3 },
                new FieldInfoModel { Name = "Raw", TypeName = "OptionalProperty", Offset = 0x118, Size = 8, ArrayDim = 2 },
                // tail gap to 0x140 → tail padding
            },
        };

        var live = new List<LiveFieldValue>
        {
            new() { Name = "Opt_Int_Set", TypeName = "OptionalProperty", Offset = 0x00, Size = 8 },
            new() { Name = "Xform", TypeName = "StructProperty", StructTypeName = "FTransform", Offset = 0x10, Size = 0x60 },
            new()
            {
                Name = "Hits", TypeName = "ArrayProperty",
                ArrayInnerType = "StructProperty", ArrayStructType = "FHitResult",
                Offset = 0x70, Size = 0x10,
            },
        };

        // UE names that are not C++ identifiers as they stand (SdkMemberNameTests has one case
        // each). The regex oracle above cannot see these -- `int32_t class;` is TYPE NAME-shaped --
        // so only the compile rig proves they are renamed into something cl.exe accepts.
        var clash = new ClassInfoModel
        {
            Name = "FSdkNameClash",
            SuperName = "",
            PropertiesSize = 0x58,
            Fields =
            {
                new FieldInfoModel { Name = "class", TypeName = "IntProperty", Offset = 0x00, Size = 4 },
                new FieldInfoModel { Name = "default", TypeName = "FloatProperty", Offset = 0x04, Size = 4 },
                new FieldInfoModel { Name = "StaticClass", TypeName = "IntProperty", Offset = 0x08, Size = 4 },
                new FieldInfoModel { Name = "Value", TypeName = "IntProperty", Offset = 0x0C, Size = 4 },
                new FieldInfoModel { Name = "Value", TypeName = "IntProperty", Offset = 0x10, Size = 4 },
                new FieldInfoModel { Name = "Max Health", TypeName = "FloatProperty", Offset = 0x14, Size = 4 },
                new FieldInfoModel { Name = "FName", TypeName = "IntProperty", Offset = 0x18, Size = 4 },
                // 0x1C..0x1F is a gap → `Pad_001C`, which the next-but-one member also claims
                new FieldInfoModel { Name = "Tag", TypeName = "NameProperty", Offset = 0x20, Size = 8 },
                new FieldInfoModel { Name = "Pad_001C", TypeName = "IntProperty", Offset = 0x28, Size = 4 },
                new FieldInfoModel { Name = "FVector", TypeName = "IntProperty", Offset = 0x2C, Size = 4 },
                new FieldInfoModel { Name = "Loc", TypeName = "StructProperty", StructType = "FVector", Offset = 0x30, Size = 0x18 },
                new FieldInfoModel { Name = "delete", TypeName = "BoolProperty", Offset = 0x48, Size = 1, BoolFieldMask = 0x01 },
                new FieldInfoModel { Name = "bOk", TypeName = "BoolProperty", Offset = 0x48, Size = 1, BoolFieldMask = 0x02 },
                new FieldInfoModel { Name = "EMovementMode", TypeName = "IntProperty", Offset = 0x4C, Size = 4 },
                new FieldInfoModel { Name = "Mode", TypeName = "EnumProperty", EnumName = "EMovementMode", Offset = 0x50, Size = 1 },
            },
        };

        // A whole-pool export whose TYPE names collide or are not identifiers (SdkTypeNameTests has
        // one case each): the AnimBlueprint pair that can come out inheriting from itself, a dash, a keyword,
        // and a type named like a header built-in. Listed supers-first, as GObjects has them, because
        // the export does not reorder. Its two include lines are dropped: this unit includes nothing.
        var pool = new SdkPoolDump()
            .Add("0x1", "AnimBlueprintConstantData", "ScriptStruct", "//Script/Engine/AnimBlueprintConstantData",
                 fields: new[] { new FieldInfoModel { Name = "Base", TypeName = "IntProperty", Offset = 0, Size = 4 } })
            .Add("0x10", "AnimBlueprintGeneratedConstantData", "ScriptStruct",
                 "//Game/Anim/ABP_Manny/ABP_Manny_C.AnimBlueprintGeneratedConstantData", "0x1",
                 "AnimBlueprintConstantData", 8,
                 new FieldInfoModel { Name = "MannyOnly", TypeName = "IntProperty", Offset = 4, Size = 4 })
            .Add("0x20", "AnimBlueprintGeneratedConstantData", "ScriptStruct",
                 "//Game/Anim/ABP_Quinn/ABP_Quinn_C.AnimBlueprintGeneratedConstantData", "0x10",
                 "AnimBlueprintGeneratedConstantData", 12,
                 new FieldInfoModel { Name = "QuinnOnly", TypeName = "IntProperty", Offset = 8, Size = 4 })
            .Add("0x30", "TArray", "ScriptStruct", "//Script/Weird/TArray",
                 fields: new[] { new FieldInfoModel { Name = "V", TypeName = "IntProperty", Offset = 0, Size = 4 } })
            .Add("0x40", "union", "ScriptStruct", "//Script/Weird/union",
                 fields: new[] { new FieldInfoModel { Name = "V", TypeName = "IntProperty", Offset = 0, Size = 4 } })
            .Add("0x50", "ABP_Manny_C", "AnimBlueprintGeneratedClass", "//Game/Anim/ABP_Manny/ABP_Manny_C", size: 0x28,
                 fields: new[]
                 {
                     new FieldInfoModel { Name = "Consts", TypeName = "StructProperty", StructType = "AnimBlueprintGeneratedConstantData", Offset = 0x00, Size = 8 },
                     new FieldInfoModel { Name = "Arr", TypeName = "StructProperty", StructType = "TArray", Offset = 0x08, Size = 4 },
                     new FieldInfoModel { Name = "U", TypeName = "StructProperty", StructType = "union", Offset = 0x0C, Size = 4 },
                     new FieldInfoModel { Name = "Door", TypeName = "ObjectProperty", ObjClassName = "BP_Door-Big_C", Offset = 0x10, Size = 8 },
                     new FieldInfoModel { Name = "Doors", TypeName = "ArrayProperty", InnerType = "ObjectProperty", InnerObjClass = "BP_Door-Big_C", Offset = 0x18, Size = 0x10 },
                 })
            .Add("0x60", "BP_Door-Big_C", "BlueprintGeneratedClass", "//Game/Props/BP_Door-Big/BP_Door-Big_C",
                 fields: new[] { new FieldInfoModel { Name = "Open", TypeName = "IntProperty", Offset = 0, Size = 4 } })
            // A pair whose depth-1 name (`Door_C_A`) is another type's kept name: they must go to depth 2.
            .Add("0x70", "Door_C", "BlueprintGeneratedClass", "//Game/A/Door/Door_C",
                 fields: new[] { new FieldInfoModel { Name = "V", TypeName = "IntProperty", Offset = 0, Size = 4 } })
            .Add("0x71", "Door_C", "BlueprintGeneratedClass", "//Game/B/Door/Door_C",
                 fields: new[] { new FieldInfoModel { Name = "V", TypeName = "IntProperty", Offset = 0, Size = 4 } })
            .Add("0x72", "Door_C_A", "BlueprintGeneratedClass", "//Game/Z/Door_C_A/Door_C_A",
                 fields: new[] { new FieldInfoModel { Name = "V", TypeName = "IntProperty", Offset = 0, Size = 4 } });
        var poolHeader = pool.Sdk().Replace("#pragma once", "").Replace("#include <cstdint>", "");

        return SdkExportService.GenerateClassHeaderFromSchema(schema)
             + "\n"
             + SdkExportService.GenerateClassHeader("FSdkSmokeStruct", "", 0x90, live)
             + "\n"
             + SdkExportService.GenerateClassHeaderFromSchema(clash)
             + "\n"
             + poolHeader
             + string.Concat(BlueprintPair().Select(c => SdkExportService.GenerateClassHeaderFromSchema(c) + "\n"))
             + SdkExportService.GenerateClassHeaderFromSchema(TwoFlagBytes())
             + "\n"
             + LayoutAsserts;
    }

    // [SDK-BP-UNALIGNED-TAIL-2026-12-30] A Blueprint class ends where its last variable does, and its child's first variable
    // follows at once: the engine lays both out, not a compiler.
    private static ClassInfoModel[] BlueprintPair() => new[]
    {
        new ClassInfoModel
        {
            Name = "BP_Base_C", FullPath = "//Game/BP/BP_Base.BP_Base_C", SuperName = "AActor",
            SuperPropertiesSize = 0x28, OwnPropertiesStart = 0x28, PropertiesSize = 0x31,
            Fields =
            {
                new FieldInfoModel { Name = "Target", TypeName = "ObjectProperty", ObjClassName = "AActor", Offset = 0x28, Size = 8 },
                new FieldInfoModel { Name = "bOne", TypeName = "BoolProperty", Offset = 0x30, Size = 1, BoolFieldMask = 0xFF },
            },
        },
        new ClassInfoModel
        {
            Name = "BP_Child_C", FullPath = "//Game/BP/BP_Child.BP_Child_C", SuperName = "BP_Base_C",
            SuperPropertiesSize = 0x31, OwnPropertiesStart = 0x31, PropertiesSize = 0x38,
            Fields =
            {
                new FieldInfoModel { Name = "Target", TypeName = "ObjectProperty", ObjClassName = "AActor", Offset = 0x28, Size = 8 },
                new FieldInfoModel { Name = "bOne", TypeName = "BoolProperty", Offset = 0x30, Size = 1, BoolFieldMask = 0xFF },
                new FieldInfoModel { Name = "bNew", TypeName = "BoolProperty", Offset = 0x31, Size = 1, BoolFieldMask = 0xFF },
                new FieldInfoModel { Name = "Count", TypeName = "IntProperty", Offset = 0x34, Size = 4 },
            },
        },
    };

    // [SDK-FLAG-BYTES-RUN-TOGETHER-2026-12-30] Two bytes of flags side by side, the first with its top bit unreflected.
    private static ClassInfoModel TwoFlagBytes()
    {
        var c = new ClassInfoModel { Name = "FSdkTwoFlagBytes", FullPath = "/Script/SdkSmoke.SdkTwoFlagBytes", PropertiesSize = 3 };
        for (int bit = 0; bit < 7; bit++)
            c.Fields.Add(new FieldInfoModel { Name = $"bA{bit}", TypeName = "BoolProperty", Offset = 0, Size = 1, BoolFieldMask = 1 << bit });
        c.Fields.Add(new FieldInfoModel { Name = "bB0", TypeName = "BoolProperty", Offset = 1, Size = 1, BoolFieldMask = 1 });
        c.Fields.Add(new FieldInfoModel { Name = "After", TypeName = "ByteProperty", Offset = 2, Size = 1 });
        return c;
    }

    /// <summary>What a compiler makes of the layout, held to the reflected offsets.</summary>
    private const string LayoutAsserts = """
static_assert(sizeof(BP_Base_C) == 0x31, "a Blueprint class ends where its last variable does");
static_assert(__builtin_offsetof(BP_Child_C, bNew) == 0x31, "the child's first variable follows at once");
static_assert(__builtin_offsetof(BP_Child_C, Count) == 0x34, "and the ones after it stay put");
static_assert(__builtin_offsetof(FSdkTwoFlagBytes, After) == 2, "each byte of flags is a byte of its own");
static_assert(sizeof(FSdkTwoFlagBytes) == 3, "each byte of flags is a byte of its own");

""";

    [Fact]
    public void ABlueprintClassWithAnUnalignedEnd_IsPacked_AndANativeOneNever()
    {
        var pair = BlueprintPair();
        var baseHeader = SdkExportService.GenerateClassHeaderFromSchema(pair[0]);
        int push = baseHeader.IndexOf("#pragma pack(push, 1)", StringComparison.Ordinal);
        int open = baseHeader.IndexOf("struct BP_Base_C", StringComparison.Ordinal);
        int pop = baseHeader.IndexOf("#pragma pack(pop)", StringComparison.Ordinal);
        Assert.True(push >= 0 && push < open && open < pop, baseHeader);

        // The child ends on an 8-byte boundary, so the compiler's own size is the engine's.
        Assert.DoesNotContain("#pragma pack", SdkExportService.GenerateClassHeaderFromSchema(pair[1]));

        // A native class's size is what a compiler gave it: 12 is right for three ints whatever its members look like here.
        var native = new ClassInfoModel
        {
            Name = "FTwelve", FullPath = "//Script/Engine/FTwelve", PropertiesSize = 0xC,
            Fields = { new FieldInfoModel { Name = "Ref", TypeName = "ObjectProperty", Offset = 0, Size = 8 } },
        };
        Assert.DoesNotContain("#pragma pack", SdkExportService.GenerateClassHeaderFromSchema(native));
    }

    [Fact]
    public void ABlueprintClassOfSmallMembersAlone_NeedsNoPacking()
    {
        var c = new ClassInfoModel
        {
            Name = "BP_Flags_C", FullPath = "//Game/BP/BP_Flags.BP_Flags_C", PropertiesSize = 6,
            Fields =
            {
                new FieldInfoModel { Name = "Short", TypeName = "Int16Property", Offset = 0, Size = 2 },
                new FieldInfoModel { Name = "bOne", TypeName = "BoolProperty", Offset = 5, Size = 1, BoolFieldMask = 0xFF },
            },
        };
        Assert.DoesNotContain("#pragma pack", SdkExportService.GenerateClassHeaderFromSchema(c));
    }

    [Fact]
    public void AFlagByteWithUnusedTopBits_IsClosed()
    {
        var lines = SdkExportService.GenerateClassHeaderFromSchema(TwoFlagBytes()).Split('\n').Select(l => l.Trim()).ToList();
        int last = lines.FindIndex(l => l.StartsWith("uint8_t bA6 : 1;", StringComparison.Ordinal));
        Assert.StartsWith("uint8_t : 1;", lines[last + 1]);
        Assert.StartsWith("uint8_t bB0 : 1;", lines[last + 2]);
        Assert.StartsWith("uint8_t : 7;", lines[last + 3]);
    }

    /// <summary>[SDK-CONTAINER-ENUM-2026-12-30] An enum a container holds is declared as an enum member is: by name, else by an
    /// integer of its own size, or every element after the first is read from the wrong place.</summary>
    [Theory]
    [InlineData("EnumProperty", "EMyState", 0, "EMyState")]
    [InlineData("EnumProperty", "EMyState", 4, "EMyState")]
    [InlineData("EnumProperty", "", 4, "uint32_t")]
    [InlineData("EnumProperty", "", 0, "uint8_t")]
    [InlineData("ByteProperty", "EMyState", 0, "EMyState")]
    [InlineData("ByteProperty", "", 0, "uint8_t")]
    public void AnEnumInAContainer_KeepsItsNameOrItsWidth(string type, string name, int size, string cpp)
    {
        var of = size == 0 ? null : new FieldInfoModel { TypeName = type, Size = size };
        string Cpp(FieldInfoModel f) => SdkExportService.MapCppDecl(f).Type;
        Assert.Equal($"TArray<{cpp}>", Cpp(new() { TypeName = "ArrayProperty", InnerType = type, InnerEnumName = name, InnerOf = of }));
        Assert.Equal($"TSet<{cpp}>", Cpp(new() { TypeName = "SetProperty", ElemType = type, ElemEnumName = name, ElemOf = of }));
        Assert.Equal($"TMap<{cpp}, {cpp}>", Cpp(new()
        {
            TypeName = "MapProperty", KeyType = type, KeyEnumName = name, KeyOf = of, ValueType = type, ValueEnumName = name, ValueOf = of,
        }));
    }

    /// <summary>
    /// Minimal UE-shaped stubs so the generated header is a complete translation unit with NO
    /// standard includes — that lets the rig run <c>cl /Zs</c> without a Visual Studio dev shell.
    /// </summary>
    private const string CompileUnitPrelude = """
// Generated by SdkHeaderDeclaratorTests.WritesTheCompileSmokeArtifact - do not edit.
// Compile with: uv run python tools/verify/compile_sdk_header.py
typedef unsigned char      uint8_t;
typedef signed char        int8_t;
typedef short              int16_t;
typedef unsigned short     uint16_t;
typedef int                int32_t;
typedef unsigned int       uint32_t;
typedef long long          int64_t;
typedef unsigned long long uint64_t;

struct FName { int32_t Index; int32_t Number; };
struct FString { void* Data; int32_t Num; int32_t Max; };
struct FUtf8String { void* Data; int32_t Num; int32_t Max; };
struct FAnsiString { void* Data; int32_t Num; int32_t Max; };
struct FText { void* Data; };
struct FScriptDelegate { void* Obj; FName Name; };
struct FMulticastScriptDelegate { void* Data; };
struct FMulticastInlineDelegate { void* Data; };
struct FMulticastSparseDelegate { void* Data; };
struct FFieldPath { void* Data; };
struct FVector { double X, Y, Z; };
struct FTransform { double Data[16]; };
struct FHitResult { void* Data; };

template<class T> struct TArray { T* Data; int32_t Num; int32_t Max; };
template<class K, class V> struct TMap { void* Data; };
template<class T> struct TSet { void* Data; };
template<class T> struct TSubclassOf { void* Ptr; };
template<class T> struct TWeakObjectPtr { int32_t Index; int32_t Serial; };
template<class T> struct TSoftObjectPtr { void* Ptr; };
template<class T> struct TSoftClassPtr { void* Ptr; };
template<class T> struct TLazyObjectPtr { void* Ptr; };
template<class T> struct TScriptInterface { void* Obj; void* Iface; };

class UObject { public: void* VTablePtr; };
class UClass : public UObject { public: void* ClassData; };
class AActor : public UObject { public: void* ActorData[4]; };
class UActorComponent : public UObject { public: void* ComponentData; };
class APlayerController : public AActor { public: void* ControllerData; };
class USceneComponent : public UActorComponent { public: void* SceneData; };

enum class EMovementMode : uint8_t { None = 0, Walking = 1 };


"""; // closing delimiter at column 0 on purpose: the prelude lines are not indented

    /// <summary>Walk up from the test binary to the repo root (the folder holding build.ps1 + docs).</summary>
    private static string? FindRepoRoot()
    {
        var dir = new DirectoryInfo(AppContext.BaseDirectory);
        for (int i = 0; i < 10 && dir is not null; i++, dir = dir.Parent)
        {
            if (File.Exists(Path.Combine(dir.FullName, "build.ps1"))
                && Directory.Exists(Path.Combine(dir.FullName, "docs")))
                return dir.FullName;
        }
        return null;
    }
}
