using System.Globalization;
using System.Text;
using System.Text.Json;
using UE5DumpUI.Core;
using UE5DumpUI.Models;

namespace UE5DumpUI.Services;

/// <summary>
/// Streams a full dump of classes (properties + functions), structs (properties) and enums (entries) as JSON Lines
/// (one JSON object per line). Used as input for offline analysis —
/// Python scripts under <c>scripts/analysis/</c> aggregate across
/// multiple game dumps to inform keyword tables, class-location
/// bonuses, and threshold calibration. Replaces hand-curated guesses
/// with empirically-grounded patterns.
///
/// All work is orchestrated client-side over existing pipe commands; no
/// DLL command of its own is required. The trade-off is per-class
/// round-trips, so the run time grows with the game's class count, vs.
/// zero DLL maintenance burden.
///
/// **BPGC inclusion**: like the DLL's <c>SearchProperties</c>
/// (`Aura::IsClassLikeMeta`), the dumper accepts every class-flavoured
/// metaclass (Class + BlueprintGeneratedClass + AnimBPGC +
/// WidgetBPGC + DynamicClass) so game-specific BP classes — where
/// almost all cheat-relevant properties live — are NOT dropped.
/// </summary>
public static class DumpAllService
{
    /// <summary>
    /// Class-flavoured metaclass names accepted by the dumper. Mirrors
    /// <c>Aura::IsClassLikeMeta</c> on the DLL side — keep in sync if
    /// new UClass subclasses appear in future UE versions.
    /// </summary>
    private static readonly HashSet<string> ClassLikeMetas = new(StringComparer.Ordinal)
    {
        "Class",
        "BlueprintGeneratedClass",
        "AnimBlueprintGeneratedClass",
        "WidgetBlueprintGeneratedClass",
        "DynamicClass",
    };

    /// <summary>
    /// Default chunk size for the batched walk_class fan-out. Internal
    /// so tests can hit chunk-boundary edge cases at (n-1)/n/(n+1)
    /// counts. Matches <see cref="SdkExportService.FullSdkBatchChunkSize"/>.
    /// </summary>
    internal const int WalkClassBatchChunkSize = 200;

    /// <summary>
    /// How often the class walk reports progress. By time, not every N classes: a count
    /// step goes quiet for as long as N slow walks take. Two updates a second is enough
    /// for a status line.
    /// </summary>
    internal static readonly TimeSpan ProgressReportInterval = TimeSpan.FromMilliseconds(500);

    /// <summary>
    /// Engine-package path prefixes — kept in sync with the DLL's
    /// <c>Aura::IsEnginePackage</c> (dll/src/Aura.h) so the client-side GameOnly skip
    /// matches what the DLL treats as an engine package. Prefixes have NO trailing
    /// separator: <see cref="IsEnginePath"/> checks the terminator (<c>/</c>, <c>.</c>,
    /// or end-of-string) explicitly, and first collapses <c>Ubel::GetFullName</c>'s
    /// double-leading-slash form.
    /// </summary>
    private static readonly string[] EnginePathPrefixes =
    {
        "/Script/Engine", "/Script/CoreUObject", "/Script/CoreOnline",
        "/Script/UMG", "/Script/Slate", "/Script/SlateCore", "/Script/InputCore",
        "/Script/EnhancedInput", "/Script/PhysicsCore", "/Script/NavigationSystem",
        "/Script/AIModule", "/Script/Niagara", "/Script/Paper2D",
        "/Script/CinematicCamera", "/Script/GameplayCameras", "/Script/MovieScene",
        "/Script/LevelSequence", "/Script/Landscape", "/Script/Foliage",
        "/Script/AnimGraphRuntime", "/Script/AudioMixer", "/Script/ChaosCloth",
        "/Script/ChaosSolverEngine", "/Script/ClothingSystemRuntimeNv",
        "/Script/GeometryCollectionEngine", "/Script/FieldSystemEngine",
        "/Script/ProceduralMeshComponent", "/Script/GameplayTags",
        "/Script/GameplayTasks", "/Script/GameplayAbilities", "/Script/PacketHandler",
        "/Script/PropertyAccess", "/Script/DeveloperSettings", "/Script/AssetRegistry",
        "/Script/MediaAssets", "/Script/HeadMountedDisplay",
        "/Script/CascadeRuntime",   // Cascade's plugin from UE 5.9, on by default
    };

    /// <summary>
    /// Generate a JSON-Lines dump and stream it to
    /// <paramref name="output"/>. Output schema (one object per line):
    /// <list type="bullet">
    ///   <item><c>{"kind":"meta", ...}</c> — first line; UE version,
    ///     module, object count, build, options.</item>
    ///   <item><c>{"kind":"class", "name":..., "props":[...],
    ///     "funcs":[{..., "params":[...]}]}</c> — one per class-like object; each
    ///     function with its parameters, the return included, and not a Blueprint
    ///     function's locals.</item>
    ///   <item><c>{"kind":"struct", "name":..., "props":[...]}</c> — one per
    ///     ScriptStruct / UserDefinedStruct: a class line's identity, super and props,
    ///     without functions, instance count or the Blueprint-class flag.</item>
    ///   <item><c>{"kind":"enum", "name":..., "entries":[{"name":...,"value":...}]}</c> —
    ///     one per UEnum from a single list_enums call, after the type lines.</item>
    ///   <item><c>{"kind":"error", "addr":..., "name":..., "msg":...}</c> — when a
    ///     walk or the enum list fails (the list's line has an empty addr); iteration continues.</item>
    ///   <item><c>{"kind":"summary", ...}</c> — last line; counters, what the enum list
    ///     could not say (enums_listed, enum_names_failed, enums_truncated), and how many
    ///     functions' parameters came from num_parms (params_from_num_parms).</item>
    /// </list>
    /// Returns a <see cref="DumpResult"/> carrying what the summary line
    /// reports, so the caller can compose an honest completion
    /// message from what the dump actually produced (classes emitted / errors)
    /// rather than from the output file's byte length.
    /// <paramref name="clock"/> paces the progress reports; tests pass a manual one.
    /// </summary>
    public static async Task<DumpResult> GenerateAsync(
        IDumpService dump,
        EngineState engineState,
        Stream output,
        DumpOptions? options = null,
        IProgress<DumpProgress>? progress = null,
        CancellationToken ct = default,
        TimeProvider? clock = null)
    {
        options ??= new DumpOptions();
        var walkProgress = new ProgressThrottle(clock ?? TimeProvider.System, ProgressReportInterval);

        await using var writer = new StreamWriter(output, new UTF8Encoding(false), bufferSize: 64 * 1024, leaveOpen: true)
        {
            NewLine = "\n",
            AutoFlush = false,
        };

        // ----- Meta line -----
        await WriteMetaLineAsync(writer, engineState, options, ct);

        // ----- Pass 1 (optional): count live instances per class name -----
        Dictionary<string, int>? instanceCounts = null;
        int total = 0;
        if (options.IncludeInstanceCounts)
        {
            instanceCounts = new Dictionary<string, int>(StringComparer.Ordinal);
            int offset = 0;
            const int pageSize = Constants.GObjectsWalkPageSize;
            do
            {
                ct.ThrowIfCancellationRequested();
                var page = await dump.GetObjectListAsync(offset, pageSize, ct);
                total = page.Total;
                foreach (var obj in page.Objects)
                {
                    if (string.IsNullOrEmpty(obj.ClassName)) continue;
                    instanceCounts.TryGetValue(obj.ClassName, out var c);
                    instanceCounts[obj.ClassName] = c + 1;
                }
                offset += page.Scanned > 0 ? page.Scanned : page.Objects.Count;
                progress?.Report(new DumpProgress(
                    Phase: "Counting instances",
                    Done: offset,
                    Total: total));
                if (offset >= total) break;
            } while (true);
        }

        // ----- Pass 2: walk every class-like and struct type -----
        //
        // Classes are walked in chunks of WalkClassBatchChunkSize via
        // walk_class_batch. The DLL batch is a trivial loop
        // over Ubel::WalkClassEx — same function the single walk_class
        // path uses — so each batch element is byte-identical to a
        // single-call result. WalkFunctions stays single-call per
        // emitted class (a separate optimisation candidate).
        // Any batch failure (pipe exception, unexpected element count)
        // is caught and the chunk is replayed via single WalkClassAsync
        // calls so per-class error attribution is preserved.
        int classesEmitted = 0;
        int classesSkipped = 0;
        int structsEmitted = 0;
        int structsSkipped = 0;
        int paramsFromNumParms = 0;
        int errors = 0;
        int scannedObjects = 0;
        {
            int offset = 0;
            const int pageSize = Constants.GObjectsWalkPageSize;
            var chunkBuffer = new List<UObjectNode>(WalkClassBatchChunkSize);

            do
            {
                ct.ThrowIfCancellationRequested();
                // Request per-object full paths only when GameOnly needs them for the
                // pre-walk engine-package skip below — otherwise stay on the lean path.
                var page = await dump.GetObjectListAsync(offset, pageSize, ct, includePath: options.GameOnly);
                total = page.Total;

                foreach (var obj in page.Objects)
                {
                    scannedObjects++;
                    // [DUMPALL-METACLASS-CDO] A metaclass's class-default object reads its METAclass
                    // (Default__Class is a Class), so a meta test alone admits it; IsExportedTypeRow
                    // drops it, for structs as for classes.
                    if (!IsExportedTypeRow(obj.ClassName, obj.Name))
                    {
                        continue;
                    }
                    // Pre-walk GameOnly skip: with include_path=true the object list now
                    // carries obj.FullPath (normally == the walked classInfo.FullPath), so
                    // engine classes are dropped BEFORE the walk_class round-trip. The
                    // post-walk skip in FlushClassChunkAsync stays as the authoritative
                    // backstop: it still fires when obj.FullPath is unavailable (a caller
                    // that didn't request include_path) or diverges from the walked path
                    // (the object's outer chain changed between the two pipe calls). An
                    // empty obj.FullPath simply doesn't match here (IsEnginePath("")==false),
                    // so it falls through to be walked and re-checked on classInfo.FullPath.
                    if (options.GameOnly && IsEnginePath(obj.FullPath))
                    {
                        if (IsStructMetaName(obj.ClassName)) structsSkipped++;
                        else classesSkipped++;
                        continue;
                    }

                    chunkBuffer.Add(obj);
                    if (chunkBuffer.Count >= WalkClassBatchChunkSize)
                    {
                        var c = await FlushClassChunkAsync(
                            dump, writer, chunkBuffer, instanceCounts, options,
                            classesEmitted + structsEmitted, progress, walkProgress, ct);
                        classesEmitted += c.Classes;
                        structsEmitted += c.Structs;
                        errors         += c.Errors;
                        classesSkipped += c.ClassesSkipped;
                        structsSkipped += c.StructsSkipped;
                        paramsFromNumParms += c.ParamsFromNumParms;
                        chunkBuffer.Clear();
                    }
                }

                offset += page.Scanned > 0 ? page.Scanned : page.Objects.Count;
                if (offset >= total) break;
            } while (true);

            // Final partial chunk.
            if (chunkBuffer.Count > 0)
            {
                var c = await FlushClassChunkAsync(
                    dump, writer, chunkBuffer, instanceCounts, options,
                    classesEmitted + structsEmitted, progress, walkProgress, ct);
                classesEmitted += c.Classes;
                structsEmitted += c.Structs;
                errors         += c.Errors;
                classesSkipped += c.ClassesSkipped;
                structsSkipped += c.StructsSkipped;
                paramsFromNumParms += c.ParamsFromNumParms;
                chunkBuffer.Clear();
            }
        }

        // ----- Pass 3: the enums, one list_enums call -----
        // The summary records what the list alone cannot say: whether it was obtained at all, and whether
        // the DLL could read member names or was cut short. Without them a reader comparing two dumps
        // cannot tell an enum with no entries from one whose entries could not be read.
        int enumsEmitted = 0;
        int enumsSkipped = 0;
        var enumState = new EnumListState(Listed: false, NamesFailed: false, Truncated: false);
        ct.ThrowIfCancellationRequested();
        // Done 0: nothing is counted yet, and the UI shows a report without a total as "Phase (Done)".
        progress?.Report(new DumpProgress(Phase: "Listing enums", Done: 0, Total: -1));
        EnumListResult? enumList = null;
        try
        {
            enumList = await dump.ListEnumsDetailedAsync(ct);
        }
        catch (Exception ex) when (PipeLoss.EndsTheWork(ex))
        {
            throw;
        }
        catch (Exception ex)
        {
            errors++;
            await WriteErrorLineAsync(writer, "", "list_enums", ex.Message, ct);
        }
        if (enumList != null)
        {
            enumState = new EnumListState(Listed: true, enumList.EnumNamesFailed, enumList.Truncated);
            foreach (var e in enumList.Enums)
            {
                ct.ThrowIfCancellationRequested();
                if (options.GameOnly && IsEnginePath(e.FullPath))
                {
                    enumsSkipped++;
                    continue;
                }
                await WriteEnumLineAsync(writer, e, ct);
                enumsEmitted++;
            }
        }

        // ----- Summary line -----
        await WriteSummaryLineAsync(writer, classesEmitted, classesSkipped, structsEmitted, structsSkipped,
                                    enumsEmitted, enumsSkipped, enumState, paramsFromNumParms, errors, scannedObjects, ct);
        await writer.FlushAsync();

        int written = classesEmitted + structsEmitted + enumsEmitted;
        progress?.Report(new DumpProgress(
            Phase: $"Done — {classesEmitted} classes, {structsEmitted} structs, {enumsEmitted} enums",
            Done: written,
            Total: written));

        return new DumpResult(classesEmitted, classesSkipped, errors, scannedObjects, structsEmitted, structsSkipped,
                              enumsEmitted, enumsSkipped, enumState.Listed, enumState.NamesFailed, enumState.Truncated,
                              paramsFromNumParms);
    }

    /// <summary>What the enum list said about itself, for the summary line.</summary>
    private readonly record struct EnumListState(bool Listed, bool NamesFailed, bool Truncated);

    /// <summary>What one chunk of the type walk wrote and skipped, by kind, and how many of its functions had
    /// their parameters decided by num_parms.</summary>
    private readonly record struct ChunkCounts(int Classes, int Structs, int Errors, int ClassesSkipped, int StructsSkipped,
                                               int ParamsFromNumParms);

    /// <summary>
    /// Walk a chunk of class and struct objects and emit one class or struct line per entry.
    /// Tries the batched walk_class_batch path first; on any failure
    /// (pipe exception, unexpected result count) falls back to single
    /// WalkClassAsync calls so per-class error attribution survives.
    /// WalkFunctions is invoked single-call per emitted class — that
    /// half of the per-class round-trip cost is a separate batching
    /// candidate (only walk_class is batched).
    ///
    /// Returns the chunk's counts so the caller can maintain the cumulative
    /// counters the summary line reports. The GameOnly
    /// engine-package skip is applied HERE (post-walk) because the walked
    /// <c>classInfo.FullPath</c> is the only reliable package path — the
    /// object-list <c>obj.FullPath</c> is empty unless the page was fetched with
    /// include_path, and can differ from the walked path.
    /// </summary>
    private static async Task<ChunkCounts> FlushClassChunkAsync(
        IDumpService dump,
        TextWriter writer,
        List<UObjectNode> chunk,
        Dictionary<string, int>? instanceCounts,
        DumpOptions options,
        int cumulativeEmittedBefore,
        IProgress<DumpProgress>? progress,
        ProgressThrottle walkProgress,
        CancellationToken ct)
    {
        if (chunk.Count == 0) return default;

        // Try the batched path first.
        var addrs = new string[chunk.Count];
        for (int i = 0; i < chunk.Count; i++) addrs[i] = chunk[i].Address;

        List<ClassInfoModel>? batchResult = null;
        try
        {
            var fetched = await dump.WalkClassesBatchAsync(addrs, ct);
            if (fetched.Count == chunk.Count)
                batchResult = fetched;
        }
        catch (Exception ex) when (PipeLoss.EndsTheWork(ex))
        {
            throw;
        }
        catch
        {
            // batchResult stays null → the single-call fallback below
            // keeps per-class error rows (kind=error).
        }

        int classesThisChunk = 0;
        int structsThisChunk = 0;
        int errorsThisChunk = 0;
        int classesSkippedThisChunk = 0;
        int structsSkippedThisChunk = 0;
        int paramsFromNumParmsThisChunk = 0;

        for (int i = 0; i < chunk.Count; i++)
        {
            ct.ThrowIfCancellationRequested();
            var obj = chunk[i];
            bool isStruct = IsStructMetaName(obj.ClassName);
            try
            {
                var classInfo = batchResult != null
                    ? batchResult[i]
                    : await dump.WalkClassAsync(obj.Address, ct);

                // GameOnly engine-package skip — applied on the walked path (the
                // reliable one) rather than obj.FullPath (empty without include_path). Skips
                // BEFORE WalkFunctions so an engine class costs no extra round-trip.
                if (options.GameOnly && IsEnginePath(classInfo.FullPath))
                {
                    if (isStruct) structsSkippedThisChunk++;
                    else classesSkippedThisChunk++;
                    continue;
                }

                if (isStruct && string.IsNullOrEmpty(classInfo.Name))
                {
                    // Ubel::WalkClassEx answers an address it refuses with an EMPTY ClassInfo, not an
                    // error. Written, it would be a struct named "" that a struct diff matches with any
                    // other refused one; the SDK export makes it an error line too [SDK-TYPE-NAMES].
                    errorsThisChunk++;
                    await WriteErrorLineAsync(writer, obj.Address, obj.Name, "struct walk refused (empty result)", ct);
                    continue;
                }

                if (isStruct)
                {
                    // A struct has no functions and no instances of its own to count.
                    await WriteStructLineAsync(writer, obj, classInfo, ct);
                    structsThisChunk++;
                }
                else
                {
                    List<FunctionInfoModel>? functions = null;
                    if (options.IncludeFunctions)
                    {
                        functions = await dump.WalkFunctionsAsync(obj.Address, ct);
                    }

                    int instCount = 0;
                    if (instanceCounts != null)
                    {
                        instanceCounts.TryGetValue(classInfo.Name, out instCount);
                    }

                    paramsFromNumParmsThisChunk += await WriteClassLineAsync(writer, obj, classInfo, functions, instCount, ct);
                    classesThisChunk++;
                }

                // Paced by ProgressReportInterval; Done is the cumulative
                // count of types written across chunks, not the chunk-local one.
                int cumulative = cumulativeEmittedBefore + classesThisChunk + structsThisChunk;
                if (progress != null && walkProgress.Due())
                {
                    progress.Report(new DumpProgress(
                        Phase: "Walking classes and structs",
                        Done: cumulative,
                        Total: -1));
                }
            }
            catch (Exception ex) when (PipeLoss.EndsTheWork(ex))
            {
                throw;
            }
            catch (Exception ex)
            {
                errorsThisChunk++;
                await WriteErrorLineAsync(writer, obj.Address, obj.Name, ex.Message, ct);
            }
        }

        return new ChunkCounts(classesThisChunk, structsThisChunk, errorsThisChunk,
                               classesSkippedThisChunk, structsSkippedThisChunk, paramsFromNumParmsThisChunk);
    }

    // ------------------------------------------------------------------
    // Internal: writers
    // ------------------------------------------------------------------
    // Numbers go through CultureInfo.InvariantCulture: StringBuilder.Append(int) formats with the current
    // culture, and some cultures' minus is U+2212, which is not JSON. An unreadable parameter offset is -1.

    private static async Task WriteMetaLineAsync(
        TextWriter w, EngineState es, DumpOptions opts, CancellationToken ct)
    {
        var sb = new StringBuilder(512);
        sb.Append("{\"kind\":\"meta\"");
        sb.Append(CultureInfo.InvariantCulture, $",\"ue_version\":{es.UEVersion}");
        sb.Append(",\"ue_version_detected\":").Append(es.VersionDetected ? "true" : "false");
        sb.Append(",\"is_user_override\":").Append(es.IsUserOverride ? "true" : "false");
        // [REFUSED-STRIDE-NOTICE] A refused engine's scan never ran, so the item_detect below is the DLL's starting
        // value and stride_untrusted is false on purpose; without this field an offline reader sees the two disagree
        // with no reason given.
        sb.Append(",\"version_too_old\":").Append(es.IsVersionTooOld ? "true" : "false");
        AppendJsonString(sb, ",\"module\":", es.ModuleName ?? "");
        AppendJsonString(sb, ",\"module_base\":", es.ModuleBase ?? "");
        AppendJsonString(sb, ",\"gobjects\":", es.GObjectsAddr ?? "");
        AppendJsonString(sb, ",\"gnames\":",   es.GNamesAddr ?? "");
        AppendJsonString(sb, ",\"gworld\":",   es.GWorldAddr ?? "");
        sb.Append(CultureInfo.InvariantCulture, $",\"object_count\":{es.ObjectCount}");
        // FUObjectItem layout — lets offline analysis flag UE5.7+ (un)packed dumps.
        // "packed57" addresses are UNVERIFIED reconstructions (no shipping game uses
        // it yet), so a dump captured under it must be treated as best-effort.
        AppendJsonString(sb, ",\"item_layout\":", es.ItemLayoutMode);
        sb.Append(CultureInfo.InvariantCulture, $",\"item_obj_offset\":{es.ItemObjOffset}");
        sb.Append(",\"packed_unverified\":").Append(es.ItemPacked ? "true" : "false");
        // [W4-STRIDE-TENTATIVE] The stride verdict beside it: a dump taken on a guessed stride may hold an
        // alias of the real pool (every k-th object), and offline analysis must be able to tell.
        AppendJsonString(sb, ",\"item_detect\":", es.ItemDetect);
        sb.Append(",\"stride_untrusted\":").Append(es.ItemStrideUntrusted ? "true" : "false");
        AppendJsonString(sb, ",\"pe_hash\":", es.PeHash ?? "");
        AppendJsonString(sb, ",\"publisher_thumbprint\":", es.PublisherThumbprint ?? "");
        sb.Append(CultureInfo.InvariantCulture, $",\"dumper_build\":{opts.DumperBuildNumber}");
        AppendJsonString(sb, ",\"dumper_commit\":", opts.DumperCommit ?? "");
        AppendJsonString(sb, ",\"dumped_at\":", DateTime.UtcNow.ToString("o"));
        sb.Append(",\"options\":{");
        sb.Append("\"game_only\":").Append(opts.GameOnly ? "true" : "false");
        sb.Append(",\"include_functions\":").Append(opts.IncludeFunctions ? "true" : "false");
        sb.Append(",\"include_instance_counts\":").Append(opts.IncludeInstanceCounts ? "true" : "false");
        sb.Append("}}");
        await w.WriteLineAsync(sb.ToString().AsMemory(), ct);
    }

    /// <summary>Returns how many of the functions had their parameters decided by num_parms.</summary>
    private static async Task<int> WriteClassLineAsync(
        TextWriter w,
        UObjectNode obj,
        ClassInfoModel classInfo,
        List<FunctionInfoModel>? functions,
        int instanceCount,
        CancellationToken ct)
    {
        int fromNumParms = 0;
        var sb = new StringBuilder(classInfo.Fields.Count * 100 + 256);
        sb.Append("{\"kind\":\"class\"");
        AppendJsonString(sb, ",\"name\":", classInfo.Name);
        AppendJsonString(sb, ",\"addr\":", obj.Address);
        AppendJsonString(sb, ",\"path\":", classInfo.FullPath);
        AppendJsonString(sb, ",\"meta\":", obj.ClassName);  // "Class" or "BlueprintGeneratedClass" etc.
        AppendJsonString(sb, ",\"super\":", classInfo.SuperName);
        AppendJsonString(sb, ",\"super_addr\":", classInfo.SuperAddress);
        sb.Append(",\"is_bpgc\":").Append(obj.ClassName != "Class" ? "true" : "false");
        sb.Append(CultureInfo.InvariantCulture, $",\"props_size\":{classInfo.PropertiesSize}");
        sb.Append(CultureInfo.InvariantCulture, $",\"instance_count\":{instanceCount}");
        AppendProps(sb, classInfo);

        if (functions != null)
        {
            sb.Append(",\"funcs\":[");
            for (int i = 0; i < functions.Count; i++)
            {
                if (i > 0) sb.Append(',');
                var fn = functions[i];
                sb.Append('{');
                AppendJsonString(sb, "\"name\":", fn.Name);
                AppendJsonString(sb, ",\"addr\":", fn.Address);
                AppendJsonString(sb, ",\"return_type\":", fn.ReturnType);
                sb.Append(CultureInfo.InvariantCulture, $",\"num_parms\":{fn.NumParms}");
                sb.Append(CultureInfo.InvariantCulture, $",\"parms_size\":{fn.ParmsSize}");
                sb.Append(",\"flags\":\"0x").Append(fn.FunctionFlags.ToString("X")).Append('"');
                if (AppendParams(sb, fn)) fromNumParms++;
                sb.Append('}');
            }
            sb.Append(']');
        }
        sb.Append('}');
        await w.WriteLineAsync(sb.ToString().AsMemory(), ct);
        return fromNumParms;
    }

    /// <summary>
    /// [EXTPR-539-540-2026-10-02] A function's parameters, the return included, in the DLL's order.
    /// walk_functions lists the function's whole property chain, and a Blueprint function's locals follow its
    /// parameters there; <see cref="FunctionInfoModel.Parameters"/> leaves them out, with the DLL's CPF_Parm
    /// flag or, from a DLL that predates it, num_parms. No struct_fields: the struct's own line carries them.
    /// Returns true when that fallback decided something.
    /// </summary>
    private static bool AppendParams(StringBuilder sb, FunctionInfoModel fn)
    {
        sb.Append(",\"params\":[");
        bool first = true;
        foreach (var p in fn.Parameters)
        {
            if (!first) sb.Append(',');
            first = false;
            sb.Append('{');
            AppendJsonString(sb, "\"name\":", p.Name);
            AppendJsonString(sb, ",\"type\":", p.TypeName);
            sb.Append(CultureInfo.InvariantCulture, $",\"offset\":{p.Offset}");
            sb.Append(CultureInfo.InvariantCulture, $",\"size\":{p.Size}");
            if (p.IsOut) sb.Append(",\"out\":true");
            if (p.IsReturn) sb.Append(",\"ret\":true");
            if (!string.IsNullOrEmpty(p.StructName))
                AppendJsonString(sb, ",\"struct_type\":", p.StructName);
            if (!string.IsNullOrEmpty(p.ObjectClassName))
                AppendJsonString(sb, ",\"obj_class\":", p.ObjectClassName);
            sb.Append('}');
        }
        sb.Append(']');
        return fn.ParametersFromNumParms;
    }

    /// <summary>[EXTPR-539-540-2026-10-02] A struct's line. The class line's identity, super and props, so a
    /// reader parses both the same way; no functions, instance count or Blueprint-class flag.</summary>
    private static async Task WriteStructLineAsync(
        TextWriter w, UObjectNode obj, ClassInfoModel structInfo, CancellationToken ct)
    {
        var sb = new StringBuilder(structInfo.Fields.Count * 100 + 256);
        sb.Append("{\"kind\":\"struct\"");
        AppendJsonString(sb, ",\"name\":", structInfo.Name);
        AppendJsonString(sb, ",\"addr\":", obj.Address);
        AppendJsonString(sb, ",\"path\":", structInfo.FullPath);
        AppendJsonString(sb, ",\"meta\":", obj.ClassName);  // "ScriptStruct" or "UserDefinedStruct"
        AppendJsonString(sb, ",\"super\":", structInfo.SuperName);
        AppendJsonString(sb, ",\"super_addr\":", structInfo.SuperAddress);
        sb.Append(CultureInfo.InvariantCulture, $",\"props_size\":{structInfo.PropertiesSize}");
        AppendProps(sb, structInfo);
        sb.Append('}');
        await w.WriteLineAsync(sb.ToString().AsMemory(), ct);
    }

    /// <summary>The <c>"props"</c> array, the same for a class line and a struct line.</summary>
    internal static void AppendProps(StringBuilder sb, ClassInfoModel classInfo)
    {
        sb.Append(",\"props\":[");
        for (int i = 0; i < classInfo.Fields.Count; i++)
        {
            if (i > 0) sb.Append(',');
            var f = classInfo.Fields[i];
            sb.Append('{');
            AppendJsonString(sb, "\"name\":", f.Name);
            AppendJsonString(sb, ",\"type\":", f.TypeName);
            sb.Append(CultureInfo.InvariantCulture, $",\"offset\":{f.Offset}");
            sb.Append(CultureInfo.InvariantCulture, $",\"size\":{f.Size}");
            // Reflection flags + static-array dim (auto-detect features).
            // prop_flags as an "0x" hex string — CPF_* is uint64 with high
            // bits set. Both omitted at defaults (flags 0 / dim 1).
            if (f.PropertyFlags != 0)
                sb.Append(",\"prop_flags\":\"0x").Append(f.PropertyFlags.ToString("X")).Append('"');
            if (f.ArrayDim != 1)
                sb.Append(CultureInfo.InvariantCulture, $",\"array_dim\":{f.ArrayDim}");
            if (!string.IsNullOrEmpty(f.StructType))
                AppendJsonString(sb, ",\"struct_type\":", f.StructType);
            if (!string.IsNullOrEmpty(f.InnerType))
                AppendJsonString(sb, ",\"inner_type\":", f.InnerType);
            if (!string.IsNullOrEmpty(f.InnerStructType))
                AppendJsonString(sb, ",\"inner_struct_type\":", f.InnerStructType);
            if (!string.IsNullOrEmpty(f.ObjClassName))
                AppendJsonString(sb, ",\"obj_class\":", f.ObjClassName);
            if (!string.IsNullOrEmpty(f.EnumName))
                AppendJsonString(sb, ",\"enum\":", f.EnumName);
            // [DUMP-CONTAINER-TYPES-2026-12-30] A container's size is the same whatever it holds.
            AppendIfSet(sb, ",\"inner_obj_class\":", f.InnerObjClass);
            AppendIfSet(sb, ",\"inner_enum\":", f.InnerEnumName);
            AppendIfSet(sb, ",\"key_type\":", f.KeyType);
            AppendIfSet(sb, ",\"key_struct_type\":", f.KeyStructType);
            AppendIfSet(sb, ",\"key_obj_class\":", f.KeyObjClass);
            AppendIfSet(sb, ",\"key_enum\":", f.KeyEnumName);
            AppendIfSet(sb, ",\"value_type\":", f.ValueType);
            AppendIfSet(sb, ",\"value_struct_type\":", f.ValueStructType);
            AppendIfSet(sb, ",\"value_obj_class\":", f.ValueObjClass);
            AppendIfSet(sb, ",\"value_enum\":", f.ValueEnumName);
            AppendIfSet(sb, ",\"elem_type\":", f.ElemType);
            AppendIfSet(sb, ",\"elem_struct_type\":", f.ElemStructType);
            AppendIfSet(sb, ",\"elem_obj_class\":", f.ElemObjClass);
            AppendIfSet(sb, ",\"elem_enum\":", f.ElemEnumName);
            // [DUMP-BOOL-BIT-2026-12-30] The offset of a packed flag is its byte's.
            if (f.BoolFieldMask != 0)
                sb.Append(CultureInfo.InvariantCulture, $",\"bool_mask\":{f.BoolFieldMask}");
            sb.Append('}');
        }
        sb.Append(']');
    }

    private static void AppendIfSet(StringBuilder sb, string key, string value)
    {
        if (!string.IsNullOrEmpty(value)) AppendJsonString(sb, key, value);
    }

    /// <summary>[EXTPR-539-540-2026-10-02] An enum's line, entries in the DLL's order.</summary>
    private static async Task WriteEnumLineAsync(TextWriter w, EnumDefinition e, CancellationToken ct)
    {
        var sb = new StringBuilder(e.Entries.Count * 40 + 128);
        sb.Append("{\"kind\":\"enum\"");
        AppendJsonString(sb, ",\"name\":", e.Name);
        AppendJsonString(sb, ",\"addr\":", e.Address);
        AppendJsonString(sb, ",\"path\":", e.FullPath);
        sb.Append(",\"entries\":[");
        for (int i = 0; i < e.Entries.Count; i++)
        {
            if (i > 0) sb.Append(',');
            var entry = e.Entries[i];
            sb.Append('{');
            AppendJsonString(sb, "\"name\":", entry.Name);
            sb.Append(",\"value\":").Append(entry.Value.ToString(CultureInfo.InvariantCulture));
            sb.Append('}');
        }
        sb.Append("]}");
        await w.WriteLineAsync(sb.ToString().AsMemory(), ct);
    }

    private static async Task WriteErrorLineAsync(
        TextWriter w, string addr, string name, string msg, CancellationToken ct)
    {
        var sb = new StringBuilder(256);
        sb.Append("{\"kind\":\"error\"");
        AppendJsonString(sb, ",\"addr\":", addr);
        AppendJsonString(sb, ",\"name\":", name);
        AppendJsonString(sb, ",\"msg\":", msg);
        sb.Append('}');
        await w.WriteLineAsync(sb.ToString().AsMemory(), ct);
    }

    private static async Task WriteSummaryLineAsync(
        TextWriter w, int emitted, int skipped, int structsEmitted, int structsSkipped,
        int enumsEmitted, int enumsSkipped, EnumListState enums, int paramsFromNumParms, int errors, int scanned,
        CancellationToken ct)
    {
        var sb = new StringBuilder(256);
        sb.Append("{\"kind\":\"summary\"");
        sb.Append(CultureInfo.InvariantCulture, $",\"classes_emitted\":{emitted}");
        sb.Append(CultureInfo.InvariantCulture, $",\"classes_skipped_engine\":{skipped}");
        sb.Append(CultureInfo.InvariantCulture, $",\"structs_emitted\":{structsEmitted}");
        sb.Append(CultureInfo.InvariantCulture, $",\"structs_skipped_engine\":{structsSkipped}");
        sb.Append(CultureInfo.InvariantCulture, $",\"enums_emitted\":{enumsEmitted}");
        sb.Append(CultureInfo.InvariantCulture, $",\"enums_skipped_engine\":{enumsSkipped}");
        sb.Append(",\"enums_listed\":").Append(enums.Listed ? "true" : "false");
        sb.Append(",\"enum_names_failed\":").Append(enums.NamesFailed ? "true" : "false");
        sb.Append(",\"enums_truncated\":").Append(enums.Truncated ? "true" : "false");
        sb.Append(CultureInfo.InvariantCulture, $",\"params_from_num_parms\":{paramsFromNumParms}");
        sb.Append(CultureInfo.InvariantCulture, $",\"errors\":{errors}");
        sb.Append(CultureInfo.InvariantCulture, $",\"objects_scanned\":{scanned}");
        sb.Append('}');
        await w.WriteLineAsync(sb.ToString().AsMemory(), ct);
    }

    /// <summary>
    /// JSON-escape <paramref name="value"/> and append <paramref name="prefix"/>
    /// + the encoded string to <paramref name="sb"/>. Uses
    /// <see cref="JsonEncodedText"/> so the escape rules match
    /// System.Text.Json exactly (covers control chars, quotes, backslash,
    /// non-BMP UTF-16 correctly).
    /// </summary>
    private static void AppendJsonString(StringBuilder sb, string prefix, string value)
    {
        sb.Append(prefix);
        sb.Append('"');
        sb.Append(JsonEncodedText.Encode(value ?? "").ToString());
        sb.Append('"');
    }

    /// <summary>Check whether <paramref name="fullPath"/> belongs to one of the known
    /// engine packages. Case-sensitive (UE paths are case-sensitive by convention).
    /// Faithful C# port of the DLL's <c>Aura::IsEnginePackage</c> (dll/src/Aura.h):
    /// <c>Ubel::GetFullName</c> emits engine paths as <c>//Script/Engine/Class</c> — a
    /// DOUBLE leading slash with <c>/</c> separators (dot is used only for sub-objects
    /// at depth &gt; 2, never for a top-level class). A naive <c>StartsWith("/Script/Engine.")</c>
    /// never matches that real wire form and would silently make GameOnly a no-op. So collapse
    /// the leading-slash run to a single <c>/</c>, then require the prefix to be followed
    /// by end-of-string, <c>/</c>, or <c>.</c>.</summary>
    internal static bool IsEnginePath(string fullPath)
    {
        if (string.IsNullOrEmpty(fullPath)) return false;

        int firstNonSlash = 0;
        while (firstNonSlash < fullPath.Length && fullPath[firstNonSlash] == '/') firstNonSlash++;
        if (firstNonSlash >= fullPath.Length) return false;   // empty / all slashes
        string path = "/" + fullPath.Substring(firstNonSlash);

        foreach (var prefix in EnginePathPrefixes)
        {
            if (path.StartsWith(prefix, StringComparison.Ordinal) &&
                (path.Length == prefix.Length || path[prefix.Length] == '/' || path[prefix.Length] == '.'))
                return true;
        }
        return false;
    }

    /// <summary>Whitelist check — exposed for tests.</summary>
    internal static bool IsClassLikeMetaName(string meta) => ClassLikeMetas.Contains(meta);

    /// <summary>The GObjects metas of a struct type: native, and a Blueprint user-defined one
    /// (its own UScriptStruct subclass, so its row reads "UserDefinedStruct").</summary>
    internal static bool IsStructMetaName(string meta) => meta is "ScriptStruct" or "UserDefinedStruct";

    /// <summary>A native UEnum or a Blueprint UserDefinedEnum, as Aura::IsListedEnumClass and list_enums have it.</summary>
    internal static bool IsEnumMetaName(string meta) => meta is "Enum" or "UserDefinedEnum";

    /// <summary>
    /// The GObjects rows the whole-pool exports turn into type definitions. One predicate for all of
    /// them, because copies drifted: one exporter learned UserDefinedStruct and to skip class-default
    /// objects while another kept the old rule [USMAP-UDS-MISSING]. Changing it changes every
    /// whole-pool export, Dump All's struct lines and counters included. A CDO's row reads its
    /// METAclass (Default__ScriptStruct is a ScriptStruct), so it passes a meta test; UE reserves the
    /// prefix for CDOs.
    /// </summary>
    internal static bool IsExportedTypeRow(string meta, string name) =>
        (IsClassLikeMetaName(meta) || IsStructMetaName(meta))
        && !name.StartsWith("Default__", StringComparison.Ordinal);

    /// <summary>
    /// Says when the next progress report is due. The first call is always due, so the
    /// status line leaves the previous phase as soon as the first class is written.
    /// </summary>
    internal sealed class ProgressThrottle
    {
        private readonly TimeProvider _clock;
        private readonly TimeSpan _interval;
        private long _lastReport;
        private bool _reported;

        public ProgressThrottle(TimeProvider clock, TimeSpan interval)
        {
            _clock = clock;
            _interval = interval;
        }

        public bool Due()
        {
            long now = _clock.GetTimestamp();
            if (_reported && _clock.GetElapsedTime(_lastReport, now) < _interval)
                return false;
            _lastReport = now;
            _reported = true;
            return true;
        }
    }
}

/// <summary>What a dump run actually produced — the same counters the trailing
/// <c>{"kind":"summary"}</c> line reports. Returned by
/// <see cref="DumpAllService.GenerateAsync"/> so callers can report success
/// (and its scale) from what happened, not from the file's byte length.</summary>
public sealed record DumpResult(
    int ClassesEmitted, int ClassesSkippedEngine, int Errors, int ObjectsScanned,
    int StructsEmitted = 0, int StructsSkippedEngine = 0, int EnumsEmitted = 0, int EnumsSkippedEngine = 0,
    bool EnumsListed = true, bool EnumNamesFailed = false, bool EnumsTruncated = false, int ParamsFromNumParms = 0);

/// <summary>Options controlling what the dumper emits.</summary>
public sealed record DumpOptions(
    bool GameOnly = false,
    bool IncludeFunctions = true,
    bool IncludeInstanceCounts = true,
    int DumperBuildNumber = 0,
    string? DumperCommit = null);

/// <summary>Progress payload — Done/Total of -1 means "indeterminate".</summary>
public sealed record DumpProgress(string Phase, int Done, int Total);
