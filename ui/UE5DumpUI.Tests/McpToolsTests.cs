using System.Globalization;
using System.Text.Json.Nodes;
using System.Text.RegularExpressions;
using UE5DumpUI.Mcp;
using UE5DumpUI.Models;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// [PIPE-PER-PROCESS-2026-11-06] The MCP tool catalogue: what every tool advertises, what it sends the DLL,
/// and what it hands back. A fake game records each request and answers from a script, so no pipe is involved.
/// </summary>
public sealed class McpToolsTests
{
    // ── Rig ─────────────────────────────────────────────────────────────────────────────────────────────

    /// <summary>A game that records every request and answers by command; its scan is in <see cref="State"/>
    /// (Ready unless told otherwise), which the real link reads from scan_status and get_pointers.</summary>
    private sealed class FakeGame : IMcpGame
    {
        public List<JsonObject> Sent { get; } = new();
        public Dictionary<string, Func<JsonObject, JsonObject>> Answers { get; } = new();
        public McpScanState State { get; set; } = McpScanState.Ready;
        /// <summary>The DLL build get_pointers reports: one the gameplay and raw write tools accept unless a test says
        /// otherwise. The invoke and field grants have later floors (Constants.McpMinDllBuildFor*), which their games
        /// set.</summary>
        public int DllBuild { get; set; } = 3714;
        /// <summary>The timeout each request was sent with, in order.</summary>
        public List<TimeSpan> Timeouts { get; } = new();
        public string? PendingNotice { get; set; }
        public int ScanChecks { get; private set; }

        /// <summary>The game run get_pointers reports, which a grant and an admission are keyed on.</summary>
        public const string Run = "1DB5F0A2C3E4D50";
        /// <summary>The session's grants, on the game rather than the catalogue: Tool() builds a new catalogue for every
        /// call, and a grant must outlive one call. A grants host, with the toggles and movement grants given for this
        /// game's run unless a test revokes them; the fake's send runs the same gate check as the link.</summary>
        public McpGrants Grants { get; }
        /// <summary>The UI's "Block AI writes" file as the server reads it on every call: off unless a test says so.
        /// </summary>
        public AiWriteBlockState Block { get; set; }

        public FakeGame() => Grants = Granted(() => Block);

        public static JsonObject Pointers() => new() { ["pid"] = 4242, ["process_creation_time"] = Run };
        /// <summary>Whether get_holds names this server as holding what an OFF or a reset ends: yes unless a test
        /// says the hold is someone else's or nobody's.</summary>
        public bool HoldsWhatItReleases { get; set; } = true;

        private static McpGrants Granted(Func<AiWriteBlockState> block)
        {
            var g = new McpGrants(McpWriteMode.Default, null, block);
            g.Decide(Constants.McpClaudeCodeClientName, "2.1.246");
            g.Grant(McpGrantKind.Toggles, Pointers(), out _);
            g.Grant(McpGrantKind.Movement, Pointers(), out _);
            return g;
        }

        public (IReadOnlyList<McpGameInfo> Games, bool LegacyPresent) ListGames()
            => ([new McpGameInfo(4242, "Game-Win64-Shipping.exe", "Game", true)], false);

        public int ConnectedPid => 4242;
        public string? TakeNotice() { var n = PendingNotice; PendingNotice = null; return n; }

        private McpScanReport Report()
        {
            ScanChecks++;
            bool objects = State is McpScanState.Ready;
            return new McpScanReport(State,
                new JsonObject
                {
                    ["object_count"] = objects ? 24530 : 0,
                    ["gobjects_method"] = objects ? "aob" : "not_found",
                    ["build_number"] = 1,
                    ["pid"] = 4242,
                },
                new JsonObject
                {
                    ["running"] = State == McpScanState.Running,
                    ["phase"] = State is McpScanState.Ready or McpScanState.FoundNothing ? 7 : 3,
                });
        }

        public Task<JsonObject> SendAsync(int? pid, JsonObject request, TimeSpan timeout, CancellationToken ct,
            bool requireScan = false, McpGrantCapability? grant = null)
        {
            if (requireScan)
            {
                var report = Report();
                if (report.State != McpScanState.Ready) throw new McpToolError(McpGameLink.Explain(report));
            }
            // As the link does: whose hold a release ends is read on the connection right before it.
            JsonObject? holds = null;
            if (McpGrants.IsRelease(request) && Grants.Decision != McpHostDecision.ReadOnly)
            {
                Sent.Add(new JsonObject { ["cmd"] = "get_holds" });
                Timeouts.Add(TimeSpan.FromSeconds(15));   // the link reads it with its probe timeout
                string? hold = McpGrants.ReleasedHold(request);
                var arr = new JsonArray();
                if (hold is not null && HoldsWhatItReleases)
                    arr.Add(new JsonObject
                    {
                        ["hold"] = hold, ["active"] = true,
                        ["holder"] = new JsonObject { ["kind"] = "client", ["background"] = true, ["you"] = true },
                    });
                holds = new JsonObject { ["ok"] = true, ["holds"] = arr };
            }
            string? refusal = Grants.Check(request, grant, ConnectedPid, Run, holds);
            if (refusal is not null) throw new McpToolError("Not sent: " + refusal);
            Sent.Add((JsonObject)request.DeepClone());
            Timeouts.Add(timeout);
            string cmd = request["cmd"]!.GetValue<string>();
            JsonObject reply = Answers.TryGetValue(cmd, out var f) ? f(request)
                : cmd == "get_pointers" ? new JsonObject { ["build_number"] = DllBuild, ["pid"] = 4242 }
                // The invoke path's lookups: a live object, and a class with the function ArgsFromSchema names.
                : cmd == "get_object" ? new JsonObject { ["class_addr"] = "0x7FF600002000", ["class"] = "C" }
                : cmd == "walk_functions" ? new JsonObject
                {
                    ["functions"] = new JsonArray(new JsonObject { ["name"] = "Health", ["params"] = new JsonArray() }),
                }
                : cmd == "invoke_function" ? new JsonObject { ["result"] = 0 }
                : cmd == "set_debug_camera" ? new JsonObject { ["state"] = 0 }   // the guarded command always answers one
                // Every address a live object's own, unless a test says otherwise.
                : cmd == "find_by_address" ? new JsonObject
                {
                    ["found"] = true, ["match_kind"] = "exact", ["addr"] = request["addr"]!.GetValue<string>(),
                }
                : new JsonObject();
            if (cmd == "get_pointers")
            {
                reply["pid"] ??= 4242;
                reply["process_creation_time"] ??= Run;
            }
            reply["id"] = 1;
            reply["ok"] ??= true;
            reply["_t_read_ms"] = 3;
            return Task.FromResult(reply);
        }

        public Task<McpScanReport> ScanStateAsync(int? pid, CancellationToken ct) => Task.FromResult(Report());

        public Task<(McpScanReport Before, JsonObject? Started)> StartScanAsync(int? pid, CancellationToken ct)
        {
            var before = Report();
            if (before.State != McpScanState.NotStarted) return Task.FromResult((before, (JsonObject?)null));
            var started = new JsonObject { ["cmd"] = "trigger_scan" };
            Sent.Add(started);
            var reply = Answers.TryGetValue("trigger_scan", out var f) ? f(started) : new JsonObject();
            reply["ok"] ??= true;
            return Task.FromResult((before, (JsonObject?)reply));
        }

        public IEnumerable<string> Commands => Sent.Select(r => r["cmd"]!.GetValue<string>());
    }

    /// <summary>The catalogue, with the UI's experimental switch read as <paramref name="experimental"/>.</summary>
    private static IReadOnlyList<McpTool> Catalog(FakeGame? game = null, bool experimental = true)
    {
        game ??= new FakeGame();
        return McpTools.Create(game, game.Grants, () => experimental);
    }

    private static McpTool Tool(string name, FakeGame game, bool experimental = true)
        => Catalog(game, experimental).Single(t => t.Name == name);

    private static async Task<(JsonNode? Payload, McpToolResult Result)> Call(FakeGame game, string tool,
        JsonObject? args = null)
    {
        McpToolResult result;
        try { result = await Tool(tool, game).Run(new McpArgs(args), CancellationToken.None); }
        catch (McpToolError e) { result = McpToolResult.Fail(e.Message); }
        return (result.Payload, result);
    }

    // ── The catalogue ───────────────────────────────────────────────────────────────────────────────────

    [Fact]
    public void EveryName_FitsClaudeCode_AndIsUnique()
    {
        // Claude Code drops a tool whose mcp__<server>__<tool> name passes 128 characters, and MCP asks for names of
        // [A-Za-z0-9_.-]; this catalogue keeps to the stricter lower-case snake case.
        var names = Catalog().Select(t => t.Name).ToList();
        Assert.Equal(names.Count, names.Distinct().Count());
        foreach (var n in names)
        {
            Assert.Matches("^[a-z][a-z0-9_]{2,63}$", n);
            Assert.True(("mcp__" + Constants.McpServerName + "__" + n).Length <= 128, n);
        }
    }

    [Fact]
    public void ReadOnlyHint_IsExactlyTheReadPrefix_AndTheRestIsScanStartOrAWrite()
    {
        // One allow rule, mcp__<server>__read_*, must admit every read and nothing else.
        var tools = Catalog();
        Assert.All(tools, t => Assert.Equal(t.Name.StartsWith("read_", StringComparison.Ordinal), t.ReadOnly));
        Assert.All(tools.Where(t => !t.ReadOnly), t =>
            Assert.True(t.Name is "scan_start" or "revoke_grants" || t.Name.StartsWith("write_", StringComparison.Ordinal)
                        || t.Name.StartsWith("grant_", StringComparison.Ordinal), t.Name));
        Assert.Contains(tools, t => t.Name.StartsWith("write_", StringComparison.Ordinal));
    }

    [Fact]
    public void EveryWriteTool_HasAWriteRole_AndIsMarkedDestructive()
    {
        // Whether a write is asked about is the host's decision ([MCP-WRITE-GRANTS-2026-11-14], McpServerTests);
        // what the catalogue fixes is each tool's role and the grant it needs.
        foreach (var t in Catalog())
        {
            bool write = t.Name.StartsWith("write_", StringComparison.Ordinal);
            Assert.Equal(write, t.EffectiveRole is McpToolRole.GrantedWrite or McpToolRole.PerCallWrite
                or McpToolRole.Release or McpToolRole.GrantedInvoke or McpToolRole.GrantedField);
            // A grant unlocks destructive tools: a host that auto-runs non-destructive ones must not auto-approve it.
            Assert.Equal(write || t.Name.StartsWith("grant_", StringComparison.Ordinal), t.Destructive);
            Assert.Equal(t.EffectiveRole is McpToolRole.GrantedWrite or McpToolRole.Grant or McpToolRole.GrantedInvoke
                    or McpToolRole.GrantedField,
                t.GrantKind != McpGrantKind.None);
        }
        string[] Named(Func<McpTool, bool> which) =>
            Catalog().Where(which).Select(t => t.Name).Order(StringComparer.Ordinal).ToArray();
        Assert.Equal(["write_debug_camera", "write_foreground_lock", "write_god_mode", "write_mouse_cursor",
                      "write_see_through", "write_time_dilation"],
            Named(t => t.EffectiveRole == McpToolRole.GrantedWrite && t.GrantKind == McpGrantKind.Toggles));
        Assert.Equal(["write_fly", "write_gravity_direction", "write_movement", "write_teleport"],
            Named(t => t.EffectiveRole == McpToolRole.GrantedWrite && t.GrantKind == McpGrantKind.Movement));
        Assert.Equal(["write_force_field", "write_invoke", "write_memory"],
            Named(t => t.EffectiveRole == McpToolRole.PerCallWrite));
        Assert.Equal(["write_force_field_reset"], Named(t => t.EffectiveRole == McpToolRole.Release));
        // [MCP-WRITE-GRANTS-2026-11-14] The one tool an invoke grant covers.
        Assert.Equal([Constants.McpInvokeGrantedTool],
            Named(t => t.EffectiveRole == McpToolRole.GrantedInvoke && t.GrantKind == McpGrantKind.Invoke));
        // The one tool a field grant covers.
        Assert.Equal([Constants.McpFieldGrantedTool],
            Named(t => t.EffectiveRole == McpToolRole.GrantedField && t.GrantKind == McpGrantKind.Field));
        Assert.Equal(["scan_start"], Named(t => t.EffectiveRole == McpToolRole.Scan));
    }

    [Fact]
    public void EverySchema_IsAPlainObject_WithFittingPropertyNames_AndItsRequiredDeclared()
    {
        foreach (var t in Catalog())
        {
            var s = t.InputSchema;
            Assert.Equal("object", s["type"]!.GetValue<string>());
            // Claude Code flattens a root-level anyOf / oneOf.
            Assert.False(s.ContainsKey("anyOf") || s.ContainsKey("oneOf") || s.ContainsKey("allOf"), t.Name);
            var props = s["properties"]!.AsObject();
            foreach (var (name, _) in props) Assert.Matches("^[A-Za-z0-9_.-]{1,64}$", name);
            if (s["required"] is JsonArray req)
                foreach (var r in req) Assert.True(props.ContainsKey(r!.GetValue<string>()), $"{t.Name}: {r}");
            Assert.InRange(t.Description.Length, 20, 4096);
        }
    }

    /// <summary>[MCP-WRITE-SITES-DESC] read_function_props must not tell the model every write_sites entry writes the
    /// property. The DLL proves that only for the first write_sites_via_this (a store through the object itself); the rest
    /// store through another pointer, and shared_offset says packed bools share the byte. The UI labels both, and so must
    /// the description, or the model could offer an unproven site as the field's writer.</summary>
    [Fact]
    public void ReadFunctionProps_SaysWhichWriteSitesAreProven()
    {
        string d = Catalog().Single(t => t.Name == "read_function_props").Description;
        Assert.Contains("write_sites_via_this", d);
        Assert.Contains("write_sites_truncated", d);
        Assert.Contains("shared_offset", d);
        Assert.DoesNotContain("the instructions that write each one", d);
    }

    [Fact]
    public void TheUserGuide_ListsExactlyTheToolsThereAre()
    {
        // docs/mcp.md's table is what a user reads to decide what to allow; a tool added or renamed must reach it.
        string guide = File.ReadAllText(NumericInputCoercionTests.RepoFile("docs/mcp.md"));
        var listed = Regex.Matches(guide, @"^\| `([a-z_]+)` \|", RegexOptions.Multiline)
            .Select(m => m.Groups[1].Value).ToList();
        Assert.Equal(Catalog().Select(t => t.Name).Order(), listed.Order());
    }

    [Fact]
    public void EveryGameTool_TakesAPid_AndTheGameListDoesNot()
    {
        foreach (var t in Catalog())
        {
            bool hasPid = t.InputSchema["properties"]!.AsObject().ContainsKey("pid");
            Assert.Equal(t.Name is not ("read_games" or "read_grants" or "revoke_grants"), hasPid);
        }
    }

    /// <summary>The DLL commands the server may send: the reads, the gameplay changes and the reads around them, and the
    /// raw write and invoke. Left out, and pinned out by <see cref="NeverSent"/>: what changes state another client
    /// shares (an AI beside the UI must not disturb it) -- begin_snapshot clears the name
    /// cache a UI snapshot uses, the LiveFuncs recording and trace are one per game, a rescan replaces the pointers the
    /// UI walks, reset_diagnostics and the version / timeout / packed overrides are process-wide (an AI must not lengthen
    /// the invoke timeout to dodge -5), reset_all_fields ends everyone's holds, and the marker slots and the undo point
    /// are the user's.</summary>
    internal static readonly HashSet<string> AllowedCommands =
    [
        "get_pointers", "scan_status", "trigger_scan", "search_objects", "find_object", "find_instances",
        "find_live_instance", "get_object", "find_by_address", "list_classes", "walk_class", "walk_functions",
        "walk_instance", "read_array_elements", "read_mem", "walk_world", "find_refs_to_uobject",
        "find_path_from_gworld", "get_related_objects", "get_current_target", "search_properties",
        "find_property_xrefs", "walk_function_props", "walk_function_script", "get_function_code_addr", "find_functions_by_class",
        "list_all_functions", "list_enums", "get_ce_pointer_info", "walk_datatable_rows", "begin_value_scan",
        "refine_value_scan", "query_candidates", "end_value_scan", "pipe_clients", "get_offsets",
        // the reads around the writes
        "get_holds", "teleport_get_pose", "get_movement_params", "get_time_state", "get_forced_fields",
        "seethrough_get_state",
        // the gameplay writes
        "set_god_mode", "set_movement_multiplier", "reset_movement", "set_gravity_direction",
        "reset_gravity_direction", "set_time_dilation", "reset_time_dilation", "set_debug_camera", "set_mouse_cursor",
        "fly_set", "set_foreground_lock", "seethrough_set", "force_field", "reset_field", "teleport_recall_marker",
        // the raw write and the invoke
        "write_mem", "invoke_function",
    ];

    /// <summary>Commands the server must never send, whatever a later edit allows.</summary>
    internal static readonly HashSet<string> NeverSent =
    [
        "reset_all_fields", "teleport_save_marker", "teleport_clear_marker", "teleport_recall_last",
        "teleport_to_cursor", "teleport_relative", "teleport_get_markers", "set_invoke_timeout",
        "set_ue_version_override", "set_packed_consts", "reset_diagnostics", "begin_snapshot", "pe_profile_start",
        "pe_profile_stop", "pe_trace_release", "rescan", "apply_rescan",
    ];

    [Fact]
    public void NothingNeverSent_IsAllowed()
        => Assert.Empty(AllowedCommands.Intersect(NeverSent));

    [Fact]
    public async Task EveryTool_CalledWithArgumentsItsOwnSchemaAllows_SendsOnlyAllowedCommands()
    {
        // Driven by each schema, so a tool added later is covered without a line here. Twice: on a scanned game (every
        // tool's main path) and on an unscanned one (scan_start's path that starts a scan).
        var refused = new List<string>();
        foreach (var t in Catalog())
        {
            foreach (bool scanned in new[] { true, false })
            {
                var (game, args) = await SchemaCall(t);
                game.State = scanned ? McpScanState.Ready : McpScanState.NotStarted;
                var (payload, result) = await Call(game, t.Name, args);
                if (scanned && result.IsError) refused.Add($"{t.Name}: {payload!["error"]}");
                foreach (var cmd in game.Commands)
                {
                    Assert.True(AllowedCommands.Contains(cmd), $"{t.Name} sent {cmd}");
                    Assert.DoesNotContain(cmd, NeverSent);
                }
                // A call off the game thread is never asked for.
                Assert.DoesNotContain(game.Sent, r => r.ContainsKey("direct_call"));
            }
        }
        // Every tool's schema-valid call succeeded on a scanned game, so its main path was walked.
        Assert.Empty(refused);
    }

    // ── Field grants ([MCP-WRITE-GRANTS-2026-11-14] §4.5) ─────────────────────────────────────────────

    private const string HolderPath = "//Script/DumperTest/DumperTestHolder";
    private const string DerivedPath = "//Script/DumperTest/DumperTestDerivedHolder";
    private const string HolderClass = "0x7FF600003000";
    private const string DerivedClass = "0x7FF600004000";
    // A UScriptStruct: walk_class answers for any UStruct, so only get_object's class tells it from a UClass.
    private const string StructPath = "//Script/DumperTest/DumperTestAttribute";
    private const string StructAddr = "0x7FF600006000";
    // DumperTest's Decoy: not derived from DumperTestHolder, with a HolderValue of its own at the same offset.
    private const string DecoyPath = "//Script/DumperTest/DumperTestHolderDecoy";
    private const string DecoyClass = "0x7FF600005000";

    private static JsonObject ClassField(string name, string type, int offset, int size, int arrayDim = 1,
        int boolMask = 0, string structType = "", string enumName = "")
    {
        var f = new JsonObject
        {
            ["name"] = name, ["type"] = type, ["offset"] = offset, ["size"] = size, ["array_dim"] = arrayDim,
        };
        if (boolMask != 0) f["bool_mask"] = boolMask;
        if (structType.Length > 0) f["struct_type"] = structType;
        if (enumName.Length > 0) f["enum_name"] = enumName;
        return f;
    }

    private static JsonArray HolderFields() => new(
        ClassField("HolderValue", "IntProperty", 0x2A0, 4),
        ClassField("bHolderFlag", "BoolProperty", 0x2A4, 1, boolMask: 4),
        ClassField("Mode", "ByteProperty", 0x2A5, 1, enumName: "EHolderMode"),
        ClassField("Where", "StructProperty", 0x2A8, 12, structType: "Vector"),
        ClassField("Ints", "IntProperty", 0x2B4, 4, arrayDim: 3),
        // A bitfield bool whose storage word starts at 0x2C0, its bit in that word's third byte.
        ClassField("bDeep", "BoolProperty", 0x2C0, 4, boolMask: 0x10),
        ClassField("bSlots", "BoolProperty", 0x2C8, 1, arrayDim: 2),
        ClassField("Wheres", "StructProperty", 0x2D0, 12, arrayDim: 2, structType: "Vector"));

    private static JsonObject FixedArray(string name, string type, int offset, int size, bool native, params string[] values)
        => new()
        {
            ["name"] = name, ["type"] = type, ["offset"] = offset, ["size"] = size, ["fixed_count"] = values.Length,
            ["fixed_elements"] = new JsonArray(values.Select((v, i) =>
            {
                var o = new JsonObject
                {
                    ["name"] = $"{name}[{i}]", ["type"] = type, ["offset"] = offset + size * i, ["size"] = size, ["value"] = v,
                };
                if (native) o["bool_native"] = true;
                return (JsonNode)o;
            }).ToArray()),
        };

    /// <summary>The live fields of the object at 0x1000 (a DumperTestDerivedHolder), as walk_instance sends them.
    /// </summary>
    private static JsonArray LiveFields() => new(
        new JsonObject { ["name"] = "HolderValue", ["type"] = "IntProperty", ["offset"] = 0x2A0, ["size"] = 4, ["value"] = "41" },
        FixedArray("Ints", "IntProperty", 0x2B4, 4, false, "5", "6", "7"),
        FixedArray("bSlots", "BoolProperty", 0x2C8, 1, true, "false", "false"),
        new JsonObject
        {
            ["name"] = "bHolderFlag", ["type"] = "BoolProperty", ["offset"] = 0x2A4, ["size"] = 1, ["value"] = "false",
            ["bool_mask"] = 4, ["bool_byte_offset"] = 0, ["bool_native"] = false,
        },
        new JsonObject
        {
            ["name"] = "bDeep", ["type"] = "BoolProperty", ["offset"] = 0x2C0, ["size"] = 4, ["value"] = "false",
            ["bool_mask"] = 0x10, ["bool_byte_offset"] = 2, ["bool_native"] = false,
        },
        new JsonObject
        {
            ["name"] = "Mode", ["type"] = "ByteProperty", ["offset"] = 0x2A5, ["size"] = 1, ["value"] = "0",
            // A real state named like a sentinel (Busy_MAX), then UHT's own sentinel, which is always last.
            ["enum_entries"] = new JsonArray(new JsonObject { ["v"] = 0, ["n"] = "EHolderMode::Idle" },
                new JsonObject { ["v"] = 1, ["n"] = "EHolderMode::Busy" },
                new JsonObject { ["v"] = 2, ["n"] = "EHolderMode::Busy_MAX" },
                new JsonObject { ["v"] = 3, ["n"] = "EHolderMode::EHolderMode_MAX" }),
        });

    /// <summary>A game where 0x1000 is a live DumperTestDerivedHolder, 0x2000 its class default, 0x3000 an archetype of
    /// it (a class default's subobject, as the DLL's TemplateOf names it), and DumperTestHolder its super, with an int, a
    /// packed bool, an enum byte, a struct and a static array; memory reads answer the live bytes and a write_mem answers
    /// as the DLL does. The DLL is 3718, the first whose get_object names a template.</summary>
    private static FakeGame FieldGame()
    {
        var game = new FakeGame { DllBuild = 3718 };
        // 0x12C2: bDeep's byte, a sibling bit (0x01) and another (0x20) already set.
        var memory = new Dictionary<ulong, string>
        {
            [0x12A0] = "29000000", [0x12A4] = "00", [0x12A5] = "00", [0x12C2] = "21", [0x12B8] = "06000000", [0x12C9] = "00", [0x52A0] = "07000000",
        };
        game.Answers["find_object"] = r => new JsonObject
        {
            ["addr"] = r["path"]!.GetValue<string>() switch
            {
                HolderPath => HolderClass,
                StructPath => StructAddr,
                _ => DerivedClass,
            },
        };
        game.Answers["get_object"] = r => r["addr"]!.GetValue<string>() switch
        {
            HolderClass => new JsonObject { ["name"] = "DumperTestHolder", ["full_name"] = HolderPath, ["class"] = "Class" },
            DerivedClass => new JsonObject
            {
                ["name"] = "DumperTestDerivedHolder", ["full_name"] = DerivedPath, ["class"] = "BlueprintGeneratedClass",
            },
            StructAddr => new JsonObject
            {
                ["name"] = "DumperTestAttribute", ["full_name"] = StructPath, ["class"] = "ScriptStruct",
            },
            DecoyClass => new JsonObject { ["name"] = "DumperTestHolderDecoy", ["full_name"] = DecoyPath, ["class"] = "Class" },
            "0x5000" => new JsonObject
            {
                ["name"] = "DumperTestHolderDecoy_0", ["class_addr"] = DecoyClass, ["class"] = "DumperTestHolderDecoy",
                ["template"] = "",
            },
            "0x2000" => new JsonObject
            {
                ["name"] = "Default__DumperTestDerivedHolder", ["class_addr"] = DerivedClass,
                ["class"] = "DumperTestDerivedHolder", ["template"] = "class_default",
            },
            // Named like any component: only the DLL's verdict tells it from a live object.
            "0x3000" => new JsonObject
            {
                ["name"] = "HolderComp", ["class_addr"] = DerivedClass, ["class"] = "DumperTestDerivedHolder",
                ["template"] = "template",
            },
            _ => new JsonObject
            {
                ["name"] = "DumperTestDerivedHolder_0", ["class_addr"] = DerivedClass,
                ["class"] = "DumperTestDerivedHolder", ["template"] = "",
            },
        };
        game.Answers["walk_class"] = r => new JsonObject
        {
            ["class"] = r["addr"]!.GetValue<string>() == DecoyClass
                ? new JsonObject
                {
                    ["name"] = "DumperTestHolderDecoy", ["full_path"] = DecoyPath, ["super_addr"] = "0x0",
                    ["fields"] = new JsonArray(ClassField("HolderValue", "IntProperty", 0x2A0, 4)),
                }
                : r["addr"]!.GetValue<string>() == StructAddr
                ? new JsonObject
                {
                    ["name"] = "DumperTestAttribute", ["full_path"] = StructPath, ["super_addr"] = "0x0",
                    ["fields"] = new JsonArray(ClassField("CurrentValue", "FloatProperty", 0, 4)),
                }
                : r["addr"]!.GetValue<string>() == DerivedClass
                ? new JsonObject
                {
                    ["name"] = "DumperTestDerivedHolder", ["full_path"] = DerivedPath, ["super_addr"] = HolderClass,
                    ["fields"] = HolderFields(),
                }
                : new JsonObject
                {
                    ["name"] = "DumperTestHolder", ["full_path"] = HolderPath, ["super_addr"] = "0x0",
                    ["fields"] = HolderFields(),
                },
        };
        // Through its text, as the pipe delivers it: a number built in memory is a JsonValue<int>, which the parsers'
        // GetValue<long> refuses, and a parsed one is not.
        game.Answers["walk_instance"] = r => JsonNode.Parse(new JsonObject
        {
            ["addr"] = r["addr"]!.GetValue<string>(), ["class"] = "DumperTestDerivedHolder", ["class_addr"] = DerivedClass,
            ["fields"] = LiveFields(),
        }.ToJsonString())!.AsObject();
        game.Answers["read_mem"] = r =>
        {
            McpArgs.TryParseHex(r["addr"]!.GetValue<string>(), out ulong a);
            return new JsonObject { ["bytes"] = memory.TryGetValue(a, out var b) ? b : "00" };
        };
        game.Answers["write_mem"] = r =>
        {
            McpArgs.TryParseHex(r["addr"]!.GetValue<string>(), out ulong a);
            string before = memory.TryGetValue(a, out var b) ? b : "00";
            if (!string.Equals(before, r["expect"]!.GetValue<string>(), StringComparison.OrdinalIgnoreCase))
                return new JsonObject { ["ok"] = false, ["code"] = -23, ["error"] = "changed", ["current"] = before };
            memory[a] = r["bytes"]!.GetValue<string>();
            return new JsonObject { ["before"] = before };
        };
        return game;
    }

    private static JsonObject FieldGrantArgs(string field = "HolderValue", string cls = HolderPath)
        => new() { ["field"] = field, ["class"] = cls, ["scope_ack"] = Constants.McpGrantAckField };

    private static JsonObject FieldWrite(string field, JsonNode value, string inst = "0x1000")
        => new() { ["instance_addr"] = inst, ["field"] = field, ["value"] = value };

    private static JsonObject SentWrite(FakeGame game) => game.Sent.Last(r => r["cmd"]!.GetValue<string>() == "write_mem");

    [Fact]
    public void TheFieldGrant_StatesItsScope_WithTheFieldFirst()
    {
        var tool = Tool(Constants.McpGrantToolField, new FakeGame());
        var props = tool.InputSchema["properties"]!.AsObject().Select(p => p.Key).ToList();
        Assert.True(props.IndexOf("field") >= 0 && props.IndexOf("field") < props.IndexOf("class")
                    && props.IndexOf("class") < props.IndexOf("scope_ack"), string.Join(",", props));
        Assert.Equal(Constants.McpGrantAckField,
            tool.InputSchema["properties"]!["scope_ack"]!["enum"]![0]!.GetValue<string>());
        Assert.Equal((McpToolRole.Grant, McpGrantKind.Field), (tool.EffectiveRole, tool.GrantKind));
        var write = Tool(Constants.McpFieldGrantedTool, new FakeGame());
        Assert.Equal((McpToolRole.GrantedField, McpGrantKind.Field), (write.EffectiveRole, write.GrantKind));
    }

    [Fact]
    public async Task TheFieldGrant_GrantsAScalarFieldItsClassHas_AndReadGrantsNamesIt()
    {
        var game = FieldGame();
        var (payload, result) = await Call(game, Constants.McpGrantToolField, FieldGrantArgs());
        Assert.False(result.IsError, payload?.ToJsonString());
        Assert.Equal(HolderPath + ":HolderValue", payload!["field"]!.GetValue<string>());
        Assert.Contains(Constants.McpFieldGrantedTool, payload["tools"]!.ToJsonString());
        var (grants, _) = await Call(game, "read_grants");
        Assert.Contains(grants!["grants"]!.AsArray(), g => g!["field"]?.GetValue<string>() == HolderPath + ":HolderValue");
        Assert.DoesNotContain("write_mem", game.Commands);
    }

    [Theory]
    [InlineData("Where", HolderPath)]          // a struct: not a scalar
    [InlineData("Ints", HolderPath)]           // a static array (ArrayDim 3)
    [InlineData("Ints[3]", HolderPath)]        // a value past its last
    [InlineData("Ints[01]", HolderPath)]       // no name any row has
    [InlineData("Ints[-1]", HolderPath)]
    [InlineData("Ints[]", HolderPath)]
    [InlineData("HolderValue[0]", HolderPath)] // a value of a field that is no array
    [InlineData("Wheres[1]", HolderPath)]      // one value of an array, and a struct
    [InlineData("NoSuchField", HolderPath)]
    [InlineData("HolderValue", "DumperTestHolder")]   // a short class name, not a path
    // The DLL's path lookup answers another class (the fake's DumperTestDerivedHolder), which has the field too: only the
    // check of the answer's own full name refuses it.
    [InlineData("HolderValue", "//Script/DumperTest/DumperTestHolderX")]
    // A struct's float: walk_class lists it as it would a class's, and no instance's class chain ever holds a struct.
    [InlineData("CurrentValue", StructPath)]
    public async Task TheFieldGrant_RefusesWhatItCannotWriteOrFind(string field, string cls)
    {
        var game = FieldGame();
        var (payload, result) = await Call(game, Constants.McpGrantToolField, FieldGrantArgs(field, cls));
        Assert.True(result.IsError, field);
        Assert.Contains("write_memory", payload!["error"]!.GetValue<string>());
        Assert.DoesNotContain(game.Grants.List(), g => g.Kind == McpGrantKind.Field);
    }

    [Fact]
    public async Task WriteField_WritesTheGrantedField_OnASubclassInstance_WithExpect_AndNoPrompt()
    {
        var game = FieldGame();
        await Call(game, Constants.McpGrantToolField, FieldGrantArgs());   // on the base class
        var (payload, result) = await Call(game, Constants.McpFieldGrantedTool, FieldWrite("HolderValue", 42));
        Assert.False(result.IsError, payload?.ToJsonString());
        var sent = SentWrite(game);
        Assert.Equal(("0x12A0", "2A000000", "29000000"),
            (sent["addr"]!.GetValue<string>(), sent["bytes"]!.GetValue<string>(), sent["expect"]!.GetValue<string>()));
        Assert.Equal(1, game.Grants.List().Single(g => g.Kind == McpGrantKind.Field).Uses);
        Assert.False(McpGrants.IsMarked(Tool(Constants.McpFieldGrantedTool, game).EffectiveRole, McpHostDecision.Grants));
    }

    [Theory]   // [FIXED-ARRAY-REST-2026-12-23]
    [InlineData("Ints[1]", "9", "0x12B8", "09000000", "06000000")]
    [InlineData("bSlots[1]", "true", "0x12C9", "01", "00")]
    public async Task WriteField_OneValueOfAFixedArray_IsGrantedByItsName_AndWrittenAtItsPlace(string field, string value,
        string addr, string bytes, string expect)
    {
        var game = FieldGame();
        var (granted, grant) = await Call(game, Constants.McpGrantToolField, FieldGrantArgs(field));
        Assert.False(grant.IsError, granted?.ToJsonString());
        Assert.Equal(HolderPath + ":" + field, granted!["field"]!.GetValue<string>());
        var (payload, result) = await Call(game, Constants.McpFieldGrantedTool, FieldWrite(field, value));
        Assert.False(result.IsError, payload?.ToJsonString());
        var sent = SentWrite(game);
        Assert.Equal((addr, bytes, expect),
            (sent["addr"]!.GetValue<string>(), sent["bytes"]!.GetValue<string>(), sent["expect"]!.GetValue<string>()));
        // The grant is of that value alone.
        string other = field.Replace("[1]", "[0]");
        Assert.True((await Call(game, Constants.McpFieldGrantedTool, FieldWrite(other, value))).Result.IsError);
    }

    [Fact]
    public async Task WriteField_AValueFarInItsArray_AsksTheWalkForThatMany()
    {
        var game = FieldGame();
        await Call(game, Constants.McpGrantToolField, FieldGrantArgs("Ints[1]"));
        await Call(game, Constants.McpFieldGrantedTool, FieldWrite("Ints[1]", 9));
        var walk = game.Sent.Last(r => r["cmd"]!.GetValue<string>() == "walk_instance");
        Assert.Equal(2, walk["array_limit"]!.GetValue<int>());
    }

    [Fact]
    public async Task WriteField_APackedBool_IsWrittenThroughItsMask()
    {
        var game = FieldGame();
        await Call(game, Constants.McpGrantToolField, FieldGrantArgs("bHolderFlag"));
        var (payload, result) = await Call(game, Constants.McpFieldGrantedTool, FieldWrite("bHolderFlag", true));
        Assert.False(result.IsError, payload?.ToJsonString());
        Assert.Equal(("0x12A4", "04", "00"), (SentWrite(game)["addr"]!.GetValue<string>(),
            SentWrite(game)["bytes"]!.GetValue<string>(), SentWrite(game)["expect"]!.GetValue<string>()));
    }

    [Fact]
    public async Task WriteField_AnEnumValue_MustBeOneOfItsEntries()
    {
        var game = FieldGame();
        await Call(game, Constants.McpGrantToolField, FieldGrantArgs("Mode"));
        Assert.False((await Call(game, Constants.McpFieldGrantedTool, FieldWrite("Mode", 1))).Result.IsError);
        Assert.Equal("01", SentWrite(game)["bytes"]!.GetValue<string>());
        var (_, refused) = await Call(game, Constants.McpFieldGrantedTool, FieldWrite("Mode", 7));
        Assert.True(refused.IsError);
    }

    [Theory]
    [InlineData("HolderValue", "99999999999")]   // past int32
    [InlineData("HolderValue", "abc")]
    public async Task WriteField_AValueItsTypeCannotHold_IsRefused_AndNothingWritten(string field, string value)
    {
        var game = FieldGame();
        await Call(game, Constants.McpGrantToolField, FieldGrantArgs(field));
        var (_, result) = await Call(game, Constants.McpFieldGrantedTool, FieldWrite(field, value));
        Assert.True(result.IsError);
        Assert.DoesNotContain("write_mem", game.Commands);
    }

    [Fact]
    public async Task WriteField_WithoutItsGrant_OrOnAClassDefault_IsRefused_AndNothingWritten()
    {
        var game = FieldGame();
        var (before, r1) = await Call(game, Constants.McpFieldGrantedTool, FieldWrite("HolderValue", 42));
        Assert.True(r1.IsError);
        Assert.Contains(Constants.McpGrantToolField, before!["error"]!.GetValue<string>());
        await Call(game, Constants.McpGrantToolField, FieldGrantArgs("bHolderFlag"));   // another field's grant
        Assert.True((await Call(game, Constants.McpFieldGrantedTool, FieldWrite("HolderValue", 42))).Result.IsError);
        await Call(game, Constants.McpGrantToolField, FieldGrantArgs());
        var (cdo, r2) = await Call(game, Constants.McpFieldGrantedTool, FieldWrite("HolderValue", 42, inst: "0x2000"));
        Assert.True(r2.IsError);
        Assert.Contains("class default", cdo!["error"]!.GetValue<string>());
        Assert.DoesNotContain("write_mem", game.Commands);
    }

    [Fact]
    public async Task WriteField_WhereTheObjectsWalkDisagreesWithItsClass_IsRefused_AndNothingWritten()
    {
        // The class layout puts HolderValue at 0x2A0; a walk that reports it elsewhere is another layout than the one the
        // grant was checked against, so the address computed from the class is not trusted.
        var game = FieldGame();
        game.Answers["walk_instance"] = r => JsonNode.Parse(new JsonObject
        {
            ["addr"] = r["addr"]!.GetValue<string>(), ["class_addr"] = DerivedClass,
            ["fields"] = new JsonArray(new JsonObject
            {
                ["name"] = "HolderValue", ["type"] = "IntProperty", ["offset"] = 0x2A8, ["size"] = 4, ["value"] = "41",
            }),
        }.ToJsonString())!.AsObject();
        await Call(game, Constants.McpGrantToolField, FieldGrantArgs());
        var (payload, result) = await Call(game, Constants.McpFieldGrantedTool, FieldWrite("HolderValue", 42));
        Assert.True(result.IsError, payload?.ToJsonString());
        Assert.Contains("0x2A0", payload!["error"]!.GetValue<string>());
        Assert.DoesNotContain("write_mem", game.Commands);
    }

    [Theory]
    [InlineData("0x2000", "class default")]   // named Default__, and the DLL says so
    [InlineData("0x3000", "template")]        // a template whose own name says nothing
    public async Task WriteField_OnATemplateTheDllNames_IsRefused_AndNothingWritten(string inst, string why)
    {
        // What a class default or an archetype holds reaches every instance spawned later: more than "every live
        // instance", which is what the user approved.
        var game = FieldGame();
        await Call(game, Constants.McpGrantToolField, FieldGrantArgs());
        var (payload, result) = await Call(game, Constants.McpFieldGrantedTool, FieldWrite("HolderValue", 42, inst));
        Assert.True(result.IsError, payload?.ToJsonString());
        Assert.Contains(why, payload!["error"]!.GetValue<string>());
        Assert.DoesNotContain("write_mem", game.Commands);
    }

    [Fact]
    public async Task WriteField_WhenGetObjectNamesNoTemplateVerdict_IsRefused()
    {
        // A reply without the key cannot tell a template from a live object, so it is not taken for a live one.
        var game = FieldGame();
        await Call(game, Constants.McpGrantToolField, FieldGrantArgs());
        var inner = game.Answers["get_object"];
        game.Answers["get_object"] = r =>
        {
            var o = inner(r);
            o.Remove("template");
            return o;
        };
        var (_, result) = await Call(game, Constants.McpFieldGrantedTool, FieldWrite("HolderValue", 42));
        Assert.True(result.IsError);
        Assert.DoesNotContain("write_mem", game.Commands);
    }

    [Fact]
    public async Task TheFieldGrantAndWriteField_RefuseADllOlderThan3718()
    {
        var game = FieldGame();
        game.DllBuild = 3717;
        var (grant, r1) = await Call(game, Constants.McpGrantToolField, FieldGrantArgs());
        Assert.True(r1.IsError);
        Assert.Contains("older than 3718", grant!["error"]!.GetValue<string>());
        var (write, r2) = await Call(game, Constants.McpFieldGrantedTool, FieldWrite("HolderValue", 42));
        Assert.True(r2.IsError);
        Assert.Contains("older than 3718", write!["error"]!.GetValue<string>());
        Assert.DoesNotContain("write_mem", game.Commands);
        // This floor's own reason: a 3717 DLL keeps the AI's changes off the user's well enough.
        Assert.Contains("template", write["error"]!.GetValue<string>());
        Assert.DoesNotContain("off the user's", write["error"]!.GetValue<string>());
    }

    [Fact]
    public async Task TheInvokeGrant_OnADllOlderThan3717_SaysThatFloorsReason()
    {
        var game = InvokeGrantGame(HiddenFn());
        game.DllBuild = 3716;
        var (payload, result) = await Call(game, Constants.McpGrantToolInvoke, GrantArgs());
        Assert.True(result.IsError);
        string error = payload!["error"]!.GetValue<string>();
        Assert.Contains("older than 3717", error);
        Assert.Contains("the function a grant names", error);
        Assert.Contains("nothing is changed through it", error);   // the words every floor's refusal shares
    }

    [Fact]
    public async Task WriteField_AnotherRunsGrantOnTheSubclass_DoesNotHideThisRunsGrantOnTheSuper()
    {
        // An earlier run of the same pid granted the subclass's field; this run granted the base class's. The chain walk
        // starts at the subclass, so a target set taken from every run would stop there, and the admission (keyed on
        // this run) would then refuse a write this run's grant covers.
        var game = FieldGame();
        var earlier = new JsonObject { ["pid"] = 4242, ["process_creation_time"] = "1DB5F0A2C3E4D49" };
        Assert.NotNull(game.Grants.Grant(McpGrantKind.Field, earlier, out _, DerivedPath + ":HolderValue"));
        await Call(game, Constants.McpGrantToolField, FieldGrantArgs());
        var (payload, result) = await Call(game, Constants.McpFieldGrantedTool, FieldWrite("HolderValue", 42));
        Assert.False(result.IsError, payload?.ToJsonString());
        Assert.Equal(HolderPath + ":HolderValue", payload!["field"]!.GetValue<string>());
    }

    [Theory]
    [InlineData("class_addr", "0x7FF600009000")]   // the address now holds an object of another class
    [InlineData("stale", true)]
    [InlineData("unreadable", true)]
    [InlineData("no_header", true)]
    public async Task WriteField_AWalkOfAnotherObjectThanGetObjectSaw_IsRefused_AndNothingWritten(string key, object value)
    {
        // Between get_object and the walk the object can be freed and its slot reused by another class whose field of
        // the same name sits at the same offset: the walk must still be of the object whose class was resolved.
        var game = FieldGame();
        var inner = game.Answers["walk_instance"];
        game.Answers["walk_instance"] = r =>
        {
            var o = inner(r);
            o[key] = value is bool b ? JsonValue.Create(b) : JsonValue.Create((string)value);
            return o;
        };
        await Call(game, Constants.McpGrantToolField, FieldGrantArgs());
        var (payload, result) = await Call(game, Constants.McpFieldGrantedTool, FieldWrite("HolderValue", 42));
        Assert.True(result.IsError, payload?.ToJsonString());
        Assert.DoesNotContain("write_mem", game.Commands);
    }

    [Theory]
    [InlineData("06", false)]   // the game set a sibling bit at once: this bool still reads true
    [InlineData("02", true)]    // the game cleared this bool's own bit: it did not stay
    public async Task WriteField_APackedBoolsReadBack_IsJudgedByItsOwnBit(string readBack, bool noted)
    {
        var game = FieldGame();
        var inner = game.Answers["read_mem"];
        bool written = false;
        var write = game.Answers["write_mem"];
        game.Answers["write_mem"] = r =>
        {
            written = true;
            return write(r);
        };
        game.Answers["read_mem"] = r => written && r["addr"]!.GetValue<string>() == "0x12A4"
            ? new JsonObject { ["bytes"] = readBack }
            : inner(r);
        await Call(game, Constants.McpGrantToolField, FieldGrantArgs("bHolderFlag"));
        var (payload, result) = await Call(game, Constants.McpFieldGrantedTool, FieldWrite("bHolderFlag", true));
        Assert.False(result.IsError, payload?.ToJsonString());
        Assert.Equal(noted, result.Note is not null);
    }

    [Theory]
    [InlineData("Busy_MAX", "02")]       // a real state whose name ends in _MAX: only the last entry is the sentinel
    [InlineData("2", "02")]
    public async Task WriteField_AnEnumStateNamedLikeASentinel_IsAnEntry(string value, string bytes)
    {
        var game = FieldGame();
        await Call(game, Constants.McpGrantToolField, FieldGrantArgs("Mode"));
        var (payload, result) = await Call(game, Constants.McpFieldGrantedTool, FieldWrite("Mode", value));
        Assert.False(result.IsError, payload?.ToJsonString());
        Assert.Equal(bytes, SentWrite(game)["bytes"]!.GetValue<string>());
    }

    [Theory]
    [InlineData("Busy")]                 // the short name, as a user says it
    [InlineData("EHolderMode::Busy")]    // the name as the DLL sends it
    [InlineData("busy")]
    [InlineData("1")]
    public async Task WriteField_AnEnumEntry_ByItsNameOrValue_IsWritten(string value)
    {
        var game = FieldGame();
        await Call(game, Constants.McpGrantToolField, FieldGrantArgs("Mode"));
        var (payload, result) = await Call(game, Constants.McpFieldGrantedTool, FieldWrite("Mode", value));
        Assert.False(result.IsError, payload?.ToJsonString());
        Assert.Equal("01", SentWrite(game)["bytes"]!.GetValue<string>());
    }

    [Theory]
    [InlineData("3")]                    // UHT's _MAX sentinel: no state of the enum
    [InlineData("EHolderMode_MAX")]
    [InlineData("Idl")]
    public async Task WriteField_AnEnumsSentinelOrANonEntry_IsRefused(string value)
    {
        var game = FieldGame();
        await Call(game, Constants.McpGrantToolField, FieldGrantArgs("Mode"));
        var (_, result) = await Call(game, Constants.McpFieldGrantedTool, FieldWrite("Mode", value));
        Assert.True(result.IsError);
        Assert.DoesNotContain("write_mem", game.Commands);
    }

    [Fact]
    public async Task WriteField_AnEnumWhoseEntriesCouldNotBeRead_IsRefused()
    {
        // With UEnum::Names never located the walk sends no entries, and any number that fits would otherwise pass.
        var game = FieldGame();
        var inner = game.Answers["walk_instance"];
        game.Answers["walk_instance"] = r =>
        {
            var o = inner(r);
            foreach (var f in o["fields"]!.AsArray()) f!.AsObject().Remove("enum_entries");
            o["enum_names_failed"] = true;
            return o;
        };
        await Call(game, Constants.McpGrantToolField, FieldGrantArgs("Mode"));
        var (_, result) = await Call(game, Constants.McpFieldGrantedTool, FieldWrite("Mode", 1));
        Assert.True(result.IsError);
        Assert.DoesNotContain("write_mem", game.Commands);
    }

    [Theory]
    [InlineData("42.0", "2A000000")]    // a model's JSON number, parsed as the server receives it
    [InlineData("1e3", "E8030000")]
    [InlineData("\"42.0\"", "2A000000")]
    [InlineData("-7.000", "F9FFFFFF")]
    [InlineData("4.2E1", "2A000000")]
    [InlineData("4200e-2", "2A000000")]
    public async Task WriteField_AnIntegralNumberWrittenAsADecimal_ReachesAnIntegerField(string json, string bytes)
    {
        var game = FieldGame();
        await Call(game, Constants.McpGrantToolField, FieldGrantArgs());
        var (payload, result) = await Call(game, Constants.McpFieldGrantedTool,
            FieldWrite("HolderValue", JsonNode.Parse(json)!));
        Assert.False(result.IsError, payload?.ToJsonString());
        Assert.Equal(bytes, SentWrite(game)["bytes"]!.GetValue<string>());
    }

    [Theory]
    [InlineData("42.5")]
    [InlineData("1e300")]
    // Each rounds to an integer as a double, though its text is none: judged from the text, never the rounded double.
    [InlineData("0.99999999999999999")]
    [InlineData("42.0000000000000001")]
    [InlineData("1e-400")]
    public async Task WriteField_ANumberNoIntegerFieldHolds_IsStillRefused(string json)
    {
        var game = FieldGame();
        await Call(game, Constants.McpGrantToolField, FieldGrantArgs());
        var (_, result) = await Call(game, Constants.McpFieldGrantedTool, FieldWrite("HolderValue", JsonNode.Parse(json)!));
        Assert.True(result.IsError);
        Assert.DoesNotContain("write_mem", game.Commands);
    }

    [Theory]
    [InlineData("field", "field", "HolderValue")]              // every other field argument is the bare name
    [InlineData("invoke", "function", "SetActorHiddenInGame")]
    public async Task RevokeGrants_ABareName_IsRefused_NamingTheFormItNeeds(string kind, string key, string name)
    {
        // A bare name matched no grant and returned revoked 0: the grant the user wanted ended stayed.
        var game = FieldGame();
        await Call(game, Constants.McpGrantToolField, FieldGrantArgs());
        var (payload, result) = await Call(game, "revoke_grants", new JsonObject { ["kind"] = kind, [key] = name });
        Assert.True(result.IsError, payload?.ToJsonString());
        Assert.Contains("read_grants", payload!["error"]!.GetValue<string>());
        Assert.Single(game.Grants.List(), g => g.Kind == McpGrantKind.Field);
    }

    [Fact]
    public async Task RevokeGrants_AFullNameNoGrantHas_SaysSo()
    {
        var game = FieldGame();
        var (payload, result) = await Call(game, "revoke_grants",
            new JsonObject { ["kind"] = "field", ["field"] = HolderPath + ":bHolderFlag" });
        Assert.False(result.IsError, payload?.ToJsonString());
        Assert.Equal(0, payload!["revoked"]!.GetValue<int>());
        Assert.Contains("read_grants", result.Note ?? "");
    }

    [Fact]
    public async Task WriteField_APackedBool_KeepsItsSiblings_AndClearsOnlyItsOwnBit()
    {
        var game = FieldGame();
        await Call(game, Constants.McpGrantToolField, FieldGrantArgs("bDeep"));
        // Its byte is the storage word's third (bool_byte_offset 2), and holds two other bools' bits.
        Assert.False((await Call(game, Constants.McpFieldGrantedTool, FieldWrite("bDeep", true))).Result.IsError);
        Assert.Equal(("0x12C2", "31", "21"), (SentWrite(game)["addr"]!.GetValue<string>(),
            SentWrite(game)["bytes"]!.GetValue<string>(), SentWrite(game)["expect"]!.GetValue<string>()));
        Assert.False((await Call(game, Constants.McpFieldGrantedTool, FieldWrite("bDeep", false))).Result.IsError);
        Assert.Equal(("21", "31"), (SentWrite(game)["bytes"]!.GetValue<string>(),
            SentWrite(game)["expect"]!.GetValue<string>()));
    }

    [Fact]
    public async Task WriteField_ASameNamedFieldOnAClassOutsideTheGrant_IsRefused_AndNothingWritten()
    {
        // The Decoy's HolderValue sits at the same offset, but the Decoy does not derive from the granted class.
        var game = FieldGame();
        await Call(game, Constants.McpGrantToolField, FieldGrantArgs());
        var (payload, result) = await Call(game, Constants.McpFieldGrantedTool, FieldWrite("HolderValue", 42, "0x5000"));
        Assert.True(result.IsError, payload?.ToJsonString());
        Assert.Contains(Constants.McpGrantToolField, payload!["error"]!.GetValue<string>());
        Assert.DoesNotContain("write_mem", game.Commands);
    }

    [Fact]
    public async Task RevokeGrants_EndsOneFieldsGrant()
    {
        var game = FieldGame();
        await Call(game, Constants.McpGrantToolField, FieldGrantArgs());
        await Call(game, Constants.McpGrantToolField, FieldGrantArgs("bHolderFlag"));
        var (payload, result) = await Call(game, "revoke_grants",
            new JsonObject { ["kind"] = "field", ["field"] = HolderPath + ":HolderValue" });
        Assert.False(result.IsError, payload?.ToJsonString());
        Assert.Equal(1, payload!["revoked"]!.GetValue<int>());
        Assert.Single(game.Grants.List(), g => g.Kind == McpGrantKind.Field);
    }

    /// <summary>A game and a schema-valid call for one tool. An invoke grant and its call need a function the game
    /// declares, by full name, which no schema can say; revoke_grants' function goes with kind invoke.</summary>
    private static async Task<(FakeGame Game, JsonObject Args)> SchemaCall(McpTool t)
    {
        var args = ArgsFromSchema(t.InputSchema);
        if (t.Name == Constants.McpGrantToolInvoke) return (InvokeGrantGame(HiddenFn()), GrantArgs());
        if (t.Name == Constants.McpInvokeGrantedTool)
        {
            var game = InvokeGrantGame(HiddenFn());
            await Call(game, Constants.McpGrantToolInvoke, GrantArgs());
            game.Sent.Clear();
            return (game, HiddenCall());
        }
        if (t.Name == Constants.McpGrantToolField) return (FieldGame(), FieldGrantArgs());
        if (t.Name == Constants.McpFieldGrantedTool)
        {
            var game = FieldGame();
            await Call(game, Constants.McpGrantToolField, FieldGrantArgs());
            game.Sent.Clear();
            return (game, FieldWrite("HolderValue", 42));
        }
        if (t.Name == "revoke_grants")
        {
            args.Remove("function");
            args.Remove("field");
        }
        return (new FakeGame(), args);
    }

    [Fact]
    public void TheMcpSource_NamesNoDllCommandBeyondTheReadSet()
    {
        // The dynamic test above follows each tool's main path; this one reads every string literal under Mcp/ against
        // the DLL's whole command vocabulary (Renge.h), so a command on a path the test does not reach is seen too.
        string renge = File.ReadAllText(NumericInputCoercionTests.RepoFile("dll/src/Renge.h"));
        var vocabulary = Regex.Matches(renge, "CMD_[A-Z0-9_]+\\s*=\\s*\"([a-z0-9_]+)\"")
            .Select(m => m.Groups[1].Value).ToHashSet();
        Assert.True(vocabulary.Count >= 100, $"Renge.h vocabulary read as {vocabulary.Count}");
        Assert.Subset(vocabulary, AllowedCommands);

        var mcpDir = Path.GetDirectoryName(NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/Mcp/McpTools.cs"))!;
        var used = new HashSet<string>();
        foreach (var file in Directory.EnumerateFiles(mcpDir, "*.cs"))
            foreach (Match m in Regex.Matches(File.ReadAllText(file), "\"([a-z0-9_]+)\""))
                if (vocabulary.Contains(m.Groups[1].Value)) used.Add(m.Groups[1].Value);
        Assert.NotEmpty(used);
        foreach (var cmd in used) Assert.True(AllowedCommands.Contains(cmd), $"Mcp/ names the DLL command {cmd}");
    }

    /// <summary>A value for every property but pid, each one its schema allows: the optional ones too, since a rule
    /// a schema cannot state ("class_name or name_filter") would otherwise refuse the call.</summary>
    private static JsonObject ArgsFromSchema(JsonObject schema)
    {
        var args = new JsonObject();
        var props = schema["properties"]!.AsObject();
        foreach (var (name, node) in props)
        {
            if (name == "pid") continue;
            var p = node!.AsObject();
            string type = p["type"]!.GetValue<string>();
            args[name] = type switch
            {
                "integer" => name == "session_id" ? 7 : p["minimum"]?.GetValue<int>() ?? 1,
                // A bounded number's own floor (Fly's speed starts at 50); 1.5 fits every other one.
                "number" => p["minimum"]?.GetValue<double>() ?? 1.5,
                "boolean" => false,
                "array" => new JsonArray(),
                "object" => new JsonObject(),
                _ when p["enum"] is JsonArray e => e[0]!.GetValue<string>(),
                _ when p.ContainsKey("pattern") => "0x7FF600001000",
                _ => "Health",
            };
        }
        return args;
    }

    // ── Grants ([MCP-WRITE-GRANTS-2026-11-14]) ──────────────────────────────────────────────────────────

    /// <summary>A call of each write a grant covers that turns something on, so it is no release.</summary>
    private static readonly (string Tool, McpGrantKind Kind, string Args, string Cmd)[] CoveredOn =
    [
        ("write_god_mode", McpGrantKind.Toggles, """{"enable":true}""", "set_god_mode"),
        ("write_debug_camera", McpGrantKind.Toggles, """{"enable":true}""", "set_debug_camera"),
        ("write_mouse_cursor", McpGrantKind.Toggles, """{"show":true}""", "set_mouse_cursor"),
        ("write_time_dilation", McpGrantKind.Toggles, """{"target":"global","value":0.5}""", "set_time_dilation"),
        ("write_see_through", McpGrantKind.Toggles, """{"enable":true,"count":3}""", "seethrough_set"),
        ("write_foreground_lock", McpGrantKind.Toggles, """{"enable":true}""", "set_foreground_lock"),
        ("write_movement", McpGrantKind.Movement, """{"knob":"walk_speed","multiplier":1.5}""",
         "set_movement_multiplier"),
        ("write_gravity_direction", McpGrantKind.Movement, """{"x":0,"y":0,"z":-1}""", "set_gravity_direction"),
        ("write_fly", McpGrantKind.Movement, """{"enable":true}""", "fly_set"),
        ("write_teleport", McpGrantKind.Movement, """{"x":1,"y":2,"z":3}""", "teleport_recall_marker"),
    ];

    private static string ErrorOf(JsonNode? payload) => payload?["error"]?.GetValue<string>() ?? "";

    [Fact]
    public async Task WithoutItsGrant_EveryCoveredWrite_IsRefusedNamingTheGrant_AndChangesNothing()
    {
        Assert.Equal(
            Catalog().Where(t => t.EffectiveRole == McpToolRole.GrantedWrite).Select(t => t.Name)
                .Order(StringComparer.Ordinal),
            CoveredOn.Select(c => c.Tool).Order(StringComparer.Ordinal));
        foreach (var (tool, kind, args, cmd) in CoveredOn)
        {
            var game = new FakeGame();
            // The guarded camera answers with the state it reached; the default 0 would read as a toggle that failed.
            game.Answers["set_debug_camera"] = r => new JsonObject { ["state"] = r["enable"]!.GetValue<bool>() ? 1 : 0 };
            game.Grants.Revoke(kind);   // the other kind's grant stays, and does not stand in for this one
            var (payload, result) = await Call(game, tool, (JsonObject)JsonNode.Parse(args)!);
            Assert.True(result.IsError, tool);
            // Refused by the tool, naming the exact grant, before the send: the fake's gate never saw a write.
            Assert.Contains(McpGrants.GrantToolFor(kind), ErrorOf(payload));
            Assert.DoesNotContain("Not sent", ErrorOf(payload));
            Assert.All(game.Commands, c => Assert.True(McpGrants.ReadCommands.Contains(c), $"{tool} sent {c}"));

            Assert.NotNull(game.Grants.Grant(kind, FakeGame.Pointers(), out _));
            var (after, granted) = await Call(game, tool, (JsonObject)JsonNode.Parse(args)!);
            Assert.False(granted.IsError, $"{tool}: {ErrorOf(after)}");
            Assert.Contains(cmd, game.Commands);
        }
    }

    [Fact]
    public async Task UnderGrants_ThePerCallWrites_NeedNoGrant()
    {
        foreach (var name in new[] { "write_memory", "write_invoke", "write_force_field" })
        {
            var game = new FakeGame();
            game.Grants.Revoke();
            var (payload, result) = await Call(game, name, ArgsFromSchema(Tool(name, game).InputSchema));
            Assert.False(result.IsError, $"{name}: {ErrorOf(payload)}");
        }
    }

    [Theory]
    [InlineData("write_god_mode", """{"enable":false}""", "set_god_mode")]
    [InlineData("write_foreground_lock", """{"enable":false}""", "set_foreground_lock")]
    [InlineData("write_debug_camera", """{"enable":false}""", "set_debug_camera")]
    [InlineData("write_fly", """{"enable":false}""", "fly_set")]
    [InlineData("write_movement", """{"knob":"jump","reset":true}""", "reset_movement")]
    [InlineData("write_gravity_direction", """{"reset":true}""", "reset_gravity_direction")]
    [InlineData("write_time_dilation", """{"target":"pawn","reset":true}""", "reset_time_dilation")]
    [InlineData("write_force_field_reset", """{"class_name":"Pawn","field_name":"bCanBeDamaged"}""",
        "reset_field")]
    public async Task AnOffOrAReset_NeedsNoGrant(string tool, string args, string cmd)
    {
        var game = new FakeGame();
        game.Grants.Revoke();
        var (payload, result) = await Call(game, tool, (JsonObject)JsonNode.Parse(args)!);
        Assert.False(result.IsError, ErrorOf(payload));
        Assert.Contains(cmd, game.Commands);
    }

    [Fact]
    public async Task SeeThroughOff_LeavesTheCountAlone()
    {
        // seethrough_set applies its global count before enable, and nobody turning it off needs a new count.
        var game = new FakeGame();
        var (payload, result) = await Call(game, "write_see_through",
            new JsonObject { ["enable"] = false, ["count"] = 5 });
        Assert.False(result.IsError, ErrorOf(payload));
        Assert.False(game.Sent.Single(r => r["cmd"]!.GetValue<string>() == "seethrough_set").ContainsKey("count"));
    }

    [Fact]
    public async Task SeeThroughOff_DropsOnlyThisServersClaim_AndNeedsNoGrant()
    {
        // An explicit OFF drops every claim, the user's and CE's too; own_claim drops only this server's, and the DLL
        // turns See-through off only with the last claim.
        var game = new FakeGame();
        game.Grants.Revoke();
        var (payload, result) = await Call(game, "write_see_through", new JsonObject { ["enable"] = false });
        Assert.False(result.IsError, ErrorOf(payload));
        var off = game.Sent.Single(r => r["cmd"]!.GetValue<string>() == "seethrough_set");
        Assert.True(off["own_claim"]!.GetValue<bool>());
        Assert.False(off["enable"]!.GetValue<bool>());
    }

    [Theory]
    [InlineData("still_held", "stays on")]
    [InlineData("not_held", "no claim")]
    public async Task SeeThroughOff_SaysWhatStayed(string released, string words)
    {
        var game = new FakeGame();
        game.Answers["seethrough_set"] = _ => new JsonObject
        {
            ["code"] = 0, ["active"] = released == "still_held", ["released"] = released, ["state"] = 1,
        };
        var (_, result) = await Call(game, "write_see_through", new JsonObject { ["enable"] = false });
        Assert.False(result.IsError);
        Assert.Contains(words, result.Note);
    }

    [Fact]
    public async Task SeeThroughOff_OnAnOlderDll_IsRefused_AndNothingIsSent()
    {
        var game = new FakeGame { DllBuild = 3713 };
        var (payload, result) = await Call(game, "write_see_through", new JsonObject { ["enable"] = false });
        Assert.True(result.IsError);
        Assert.Contains("3714", ErrorOf(payload));
        Assert.DoesNotContain("seethrough_set", game.Commands);
    }

    [Theory]
    [InlineData("write_god_mode", "{\"enable\":false}", "set_god_mode")]
    [InlineData("write_movement", "{\"knob\":\"jump\",\"reset\":true}", "reset_movement")]
    [InlineData("write_force_field_reset", "{\"class_name\":\"Pawn\",\"field_name\":\"bCanBeDamaged\"}",
        "reset_field")]
    public async Task AnOffOfWhatThisServerDoesNotHold_IsNoRelease(string tool, string args, string cmd)
    {
        // God mode's OFF writes the normal value to every protection bool whoever made the pawn invulnerable; a reset
        // writes the knob's base whoever changed it.
        var game = new FakeGame { HoldsWhatItReleases = false };
        game.Grants.Revoke();
        var (payload, result) = await Call(game, tool, (JsonObject)JsonNode.Parse(args)!);
        Assert.True(result.IsError, tool);
        Assert.DoesNotContain(cmd, game.Commands);
        Assert.False(string.IsNullOrWhiteSpace(ErrorOf(payload)));
    }

    [Fact]
    public async Task TheTimeDilationRefusal_NeverNamesARefusedValue()
    {
        var (payload, _) = await Call(new FakeGame(), "write_time_dilation",
            new JsonObject { ["target"] = "global", ["value"] = 3.5 });
        Assert.Contains("above 0 and at most 3", ErrorOf(payload));
        Assert.DoesNotContain("from 0", ErrorOf(payload));
    }

    [Fact]
    public async Task FlyOffWithASetting_NeedsTheMovementGrant_AndSaysWhy()
    {
        // fly_set applies speed, preset and noclip before enable, as global settings no release undoes.
        var game = new FakeGame();
        game.Grants.Revoke();
        var (payload, result) = await Call(game, "write_fly", new JsonObject { ["enable"] = false, ["speed"] = 600 });
        Assert.True(result.IsError);
        Assert.Contains(Constants.McpGrantToolMovement, ErrorOf(payload));
        Assert.Contains("Only an OFF with nothing else in it needs no grant", ErrorOf(payload));
        Assert.DoesNotContain("fly_set", game.Commands);
    }

    // ── Block AI writes ([MCP-WRITE-GRANTS-2026-11-14] §4.10) ───────────────────────────────────────────

    [Fact]
    public async Task WhileTheUserBlocksAiWrites_EveryChangeIsRefused_AndNothingChangingIsSent()
    {
        var calls = new List<(string Tool, JsonObject Args)>
        {
            ("write_god_mode", new JsonObject { ["enable"] = true }),
            ("write_teleport", new JsonObject { ["x"] = 1, ["y"] = 2, ["z"] = 3 }),
            ("write_fly", new JsonObject { ["enable"] = false, ["noclip"] = true }),   // an OFF that sets: no release
            (Constants.McpGrantToolToggles, new JsonObject { ["scope_ack"] = Constants.McpGrantAckToggles }),
        };
        foreach (var name in new[] { "write_memory", "write_invoke", "write_force_field" })
            calls.Add((name, ArgsFromSchema(Tool(name, new FakeGame()).InputSchema)));
        foreach (var (tool, args) in calls)
        {
            var game = new FakeGame { Block = new AiWriteBlockState(true, 0, false) };
            var (payload, result) = await Call(game, tool, args);
            Assert.True(result.IsError, tool);
            Assert.Contains("Block AI writes", ErrorOf(payload));
            Assert.All(game.Commands, c => Assert.True(McpGrants.ReadCommands.Contains(c), $"{tool} sent {c}"));
        }
    }

    [Fact]
    public async Task WhileTheUserBlocksAiWrites_TheGrantedInvokeAndFieldTools_SayTheBlock()
    {
        // The block ends every grant, so a tool that looks for its grant first would answer "ask for a grant, or use
        // write_memory" -- two routes the block forbids -- instead of the block's own "stop".
        var field = FieldGame();
        await Call(field, Constants.McpGrantToolField, FieldGrantArgs());
        var invoke = InvokeGrantGame(HiddenFn());
        await Call(invoke, Constants.McpGrantToolInvoke, GrantArgs());
        foreach (var (game, tool, args) in new[]
                 {
                     (field, Constants.McpFieldGrantedTool, FieldWrite("HolderValue", 42)),
                     (invoke, Constants.McpInvokeGrantedTool, HiddenCall()),
                 })
        {
            // Turning the switch on writes a new stamp, which ends every grant at the server's next look.
            game.Block = new AiWriteBlockState(true, 1, false);
            var (payload, result) = await Call(game, tool, args);
            Assert.True(result.IsError, tool);
            Assert.Contains("Block AI writes", ErrorOf(payload));
            Assert.DoesNotContain("write_memory", ErrorOf(payload));
        }
    }

    [Theory]
    [InlineData("write_god_mode", """{"enable":false}""", "set_god_mode")]
    [InlineData("write_movement", """{"knob":"jump","reset":true}""", "reset_movement")]
    [InlineData("write_force_field_reset", """{"class_name":"Pawn","field_name":"bCanBeDamaged"}""", "reset_field")]
    public async Task WhileTheUserBlocksAiWrites_TheAiCanStillEndItsOwnHolds(string tool, string args, string cmd)
    {
        var game = new FakeGame { Block = new AiWriteBlockState(true, 0, false) };
        var (payload, result) = await Call(game, tool, (JsonObject)JsonNode.Parse(args)!);
        Assert.False(result.IsError, ErrorOf(payload));
        Assert.Contains(cmd, game.Commands);
    }

    [Fact]
    public async Task TurningTheBlockOnAndOff_EndsTheGrants()
    {
        var game = new FakeGame();   // the block file never written: stamp 0
        var (_, before) = await Call(game, "write_god_mode", new JsonObject { ["enable"] = true });
        Assert.False(before.IsError);
        game.Block = new AiWriteBlockState(false, 1, false);   // turned on and off again between two calls
        var (payload, after) = await Call(game, "write_god_mode", new JsonObject { ["enable"] = true });
        Assert.True(after.IsError);
        Assert.Contains(Constants.McpGrantToolToggles, ErrorOf(payload));
        var (listed, _) = await Call(game, "read_grants");
        Assert.Empty(listed!["grants"]!.AsArray());
    }

    // ── Bounds ([MCP-WRITE-GRANTS-2026-11-14]) ──────────────────────────────────────────────────────────

    /// <summary>The UI's own ranges, at and past each edge. The DLL clamps several of these silently and allows more
    /// than the UI for two (time dilation to 100, jump past 30x height), so a value outside is refused, not clamped.
    /// </summary>
    public static TheoryData<string, string, bool> Bounds => new()
    {
        { "write_time_dilation", """{"target":"global","value":3}""", true },
        { "write_time_dilation", """{"target":"global","value":3.0001}""", false },
        { "write_time_dilation", """{"target":"pawn","value":10}""", true },
        { "write_time_dilation", """{"target":"pawn","value":10.0001}""", false },
        { "write_time_dilation", """{"target":"global","value":0}""", false },
        { "write_movement", """{"knob":"walk_speed","multiplier":0.1}""", true },
        { "write_movement", """{"knob":"walk_speed","multiplier":10}""", true },
        { "write_movement", """{"knob":"walk_speed","multiplier":0.0999}""", false },
        { "write_movement", """{"knob":"gravity","multiplier":10.0001}""", false },
        // The jump slider is height, 10% to 30x; the DLL's multiplier is velocity, its square root. 5.48 is the
        // eval's rounding of the square root of 30 and lies past it.
        { "write_movement", """{"knob":"jump","multiplier":5.48}""", false },
        { "write_movement", """{"knob":"jump","multiplier":5.477}""", true },
        { "write_movement", """{"knob":"jump","multiplier":0.3}""", false },
        { "write_movement", """{"knob":"jump","multiplier":0.1}""", false },
        { "write_fly", """{"speed":50}""", true },
        { "write_fly", """{"speed":20000}""", true },
        { "write_fly", """{"speed":49.9}""", false },
        { "write_fly", """{"speed":20001}""", false },
        { "write_fly", """{"preset":2}""", true },
        { "write_fly", """{"preset":3}""", false },
        { "write_fly", """{"preset":-1}""", false },
        // The DLL's own pierce ceiling is 10 (Schlacht), as is the UI's box.
        { "write_see_through", """{"enable":true,"count":10}""", true },
        { "write_see_through", """{"enable":true,"count":11}""", false },
        { "write_see_through", """{"enable":true,"count":0}""", false },
        // A zero vector is the DLL's own OFF, which a set would carry past the gate as no release.
        { "write_gravity_direction", """{"x":0,"y":0,"z":0}""", false },
        { "write_gravity_direction", """{"x":0,"y":0,"z":-1}""", true },
    };

    [Theory]
    [MemberData(nameof(Bounds))]
    public async Task AValueOutsideTheUisOwnRange_IsRefused_BeforeAnythingIsSent(string tool, string args, bool ok)
    {
        var game = new FakeGame();
        var (payload, result) = await Call(game, tool, (JsonObject)JsonNode.Parse(args)!);
        Assert.Equal(!ok, result.IsError);
        if (!ok)
        {
            Assert.Empty(game.Sent);
            Assert.False(string.IsNullOrWhiteSpace(ErrorOf(payload)));
        }
    }

    [Fact]
    public async Task TheJumpEdges_AreTheExactSquareRoots()
    {
        foreach (double v in new[] { Math.Sqrt(0.1), Math.Sqrt(30.0) })
        {
            var (payload, result) = await Call(new FakeGame(), "write_movement",
                new JsonObject { ["knob"] = "jump", ["multiplier"] = v });
            Assert.False(result.IsError, ErrorOf(payload));
        }
    }

    [Fact]
    public void TheBoundedValues_AdvertiseTheirRange()
    {
        JsonObject Prop(string tool, string name) => Tool(tool, new FakeGame()).InputSchema["properties"]![name]!.AsObject();
        Assert.Equal(50, Prop("write_fly", "speed")["minimum"]!.GetValue<double>());
        Assert.Equal(20000, Prop("write_fly", "speed")["maximum"]!.GetValue<double>());
        Assert.Equal(10, Prop("write_see_through", "count")["maximum"]!.GetValue<int>());
        Assert.Equal(0.1, Prop("write_movement", "multiplier")["minimum"]!.GetValue<double>());
        Assert.Equal(10, Prop("write_movement", "multiplier")["maximum"]!.GetValue<double>());
        Assert.Equal(10, Prop("write_time_dilation", "value")["maximum"]!.GetValue<double>());
        Assert.Equal(0, Prop("write_time_dilation", "value")["exclusiveMinimum"]!.GetValue<double>());
    }

    // ── The grant tools ─────────────────────────────────────────────────────────────────────────────────

    private static readonly (McpGrantKind Kind, string Tool, string Ack)[] GrantTools =
    [
        (McpGrantKind.Toggles, Constants.McpGrantToolToggles, Constants.McpGrantAckToggles),
        (McpGrantKind.Movement, Constants.McpGrantToolMovement, Constants.McpGrantAckMovement),
    ];

    private static JsonObject Ack(McpGrantKind kind)
        => new() { ["scope_ack"] = GrantTools.Single(g => g.Kind == kind).Ack };

    [Fact]
    public void TheGrantTools_StateTheirScopeInTheName_AndAskForTheFixedSentence()
    {
        foreach (var (kind, name, ack) in GrantTools)
        {
            var t = Tool(name, new FakeGame());
            Assert.Equal(McpToolRole.Grant, t.EffectiveRole);
            Assert.Equal(kind, t.GrantKind);
            Assert.False(t.ReadOnly);
            var schema = t.InputSchema;
            Assert.Contains("scope_ack", schema["required"]!.AsArray().Select(n => n!.GetValue<string>()));
            Assert.Equal([ack], schema["properties"]!["scope_ack"]!["enum"]!.AsArray().Select(n => n!.GetValue<string>()));
        }
        var read = Tool("read_grants", new FakeGame());
        Assert.Equal(McpToolRole.GrantAdmin, read.EffectiveRole);
        Assert.True(read.ReadOnly);
        var revoke = Tool("revoke_grants", new FakeGame());
        Assert.Equal(McpToolRole.GrantAdmin, revoke.EffectiveRole);
        Assert.False(revoke.ReadOnly);
        Assert.False(revoke.Destructive);   // it only narrows
    }

    [Theory]
    [InlineData("yes")]
    [InlineData("")]
    [InlineData("The user asked for this.")]
    public async Task AGrantTool_RefusesAnyOtherScopeAck_AndGrantsNothing(string ack)
    {
        var game = new FakeGame();
        game.Grants.Revoke();
        var (payload, result) = await Call(game, Constants.McpGrantToolToggles, new JsonObject { ["scope_ack"] = ack });
        Assert.True(result.IsError);
        Assert.Contains(Constants.McpGrantAckToggles, ErrorOf(payload));
        Assert.Empty(game.Grants.List());
    }

    [Fact]
    public async Task AGrantTool_RefusesAnOldDll_AndGrantsNothing()
    {
        var game = new FakeGame { DllBuild = Constants.McpMinDllBuildForWrites - 1 };
        game.Grants.Revoke();
        var (payload, result) = await Call(game, Constants.McpGrantToolMovement, Ack(McpGrantKind.Movement));
        Assert.True(result.IsError);
        Assert.Contains(Constants.McpMinDllBuildForWrites.ToString(CultureInfo.InvariantCulture), ErrorOf(payload));
        Assert.Empty(game.Grants.List());
    }

    [Fact]
    public async Task AGrantTool_GrantsItsKindForThisGameRun_AndSaysWhatItCoversAndWhatEndsIt()
    {
        var game = new FakeGame();
        game.Grants.Revoke(McpGrantKind.Toggles);   // movement stays, and the reply lists it among the others
        var (payload, result) = await Call(game, Constants.McpGrantToolToggles, Ack(McpGrantKind.Toggles));
        Assert.False(result.IsError, ErrorOf(payload));
        var p = payload!.AsObject();
        var tools = p["tools"]!.AsArray().Select(n => n!.GetValue<string>()).ToList();
        Assert.Contains("write_god_mode", tools);
        Assert.Contains("write_see_through", tools);
        Assert.DoesNotContain("write_fly", tools);
        Assert.DoesNotContain("write_memory", tools);
        Assert.Equal(4242, p["game"]!["pid"]!.GetValue<int>());
        Assert.Equal("Game-Win64-Shipping.exe", p["game"]!["exe"]!.GetValue<string>());
        // A window title is the game's own text, and the game's text is data: only the OS's exe name is echoed.
        Assert.Null(p["game"]!["window_title"]);
        Assert.Contains("revoke_grants", p["ends"]!.GetValue<string>());
        Assert.Contains(Constants.McpGrantToolMovement, p["other_grants"]!.ToJsonString());
        Assert.Single(game.Grants.List(), g => g.Kind == McpGrantKind.Toggles);

        var (_, write) = await Call(game, "write_god_mode", new JsonObject { ["enable"] = true });
        Assert.False(write.IsError);
    }

    [Fact]
    public async Task ReadGrants_ListsEachGrant_AndSendsNothing()
    {
        var game = new FakeGame();
        await Call(game, "write_god_mode", new JsonObject { ["enable"] = true });
        int before = game.Sent.Count;
        var (payload, result) = await Call(game, "read_grants");
        Assert.False(result.IsError, ErrorOf(payload));
        Assert.Equal(before, game.Sent.Count);
        Assert.Equal("Grants", payload!["decision"]!.GetValue<string>());
        var grants = payload["grants"]!.AsArray();
        Assert.Equal(2, grants.Count);
        var toggles = grants.Single(g => g!["tool"]!.GetValue<string>() == Constants.McpGrantToolToggles)!;
        Assert.Equal(1, toggles["uses"]!.GetValue<long>());
        Assert.Equal(4242, toggles["pid"]!.GetValue<long>());
        Assert.Equal("Game-Win64-Shipping.exe", toggles["exe"]!.GetValue<string>());
        Assert.True(toggles["game_running"]!.GetValue<bool>());
    }

    [Fact]
    public async Task RevokeGrants_OnlyNarrows_SendsNothing_AndSaysTheHoldsStay()
    {
        var game = new FakeGame();
        var (payload, result) = await Call(game, "revoke_grants", new JsonObject { ["kind"] = "movement" });
        Assert.False(result.IsError, ErrorOf(payload));
        Assert.Empty(game.Sent);
        Assert.Equal(1, payload!["revoked"]!.GetValue<int>());
        Assert.Equal(McpGrantKind.Toggles, Assert.Single(game.Grants.List()).Kind);
        Assert.Contains("hold", payload["note"]!.GetValue<string>());

        var (all, _) = await Call(game, "revoke_grants");
        Assert.Equal(1, all!["revoked"]!.GetValue<int>());
        Assert.Empty(game.Grants.List());
        Assert.Empty(game.Sent);
    }

    // ── What the tools send ─────────────────────────────────────────────────────────────────────────────

    [Fact]
    public async Task SearchObjects_SendsTheQueryWithASmallDefaultLimit()
    {
        var game = new FakeGame();
        await Call(game, "read_search_objects", new JsonObject { ["query"] = "BP_ Enemy" });
        var req = game.Sent.Last();
        Assert.Equal("search_objects", req["cmd"]!.GetValue<string>());
        Assert.Equal("BP_ Enemy", req["query"]!.GetValue<string>());
        Assert.Equal(50, req["limit"]!.GetValue<int>());
        Assert.False(req.ContainsKey("instances_only"));
    }

    [Theory]
    [InlineData("7ff6a1b2c3d0", "0x7FF6A1B2C3D0")]
    [InlineData("0x7ff6a1b2c3d0", "0x7FF6A1B2C3D0")]
    [InlineData(" 0X10 ", "0x10")]
    public async Task Addresses_AreNormalisedToUpperHexWithThePrefix(string given, string sent)
    {
        var game = new FakeGame();
        await Call(game, "read_object", new JsonObject { ["addr"] = given });
        Assert.Equal(sent, game.Sent.Last()["addr"]!.GetValue<string>());
    }

    [Theory]
    [InlineData("zz")]
    [InlineData("0x")]
    [InlineData("0")]
    [InlineData("0x12345678901234567")]   // 17 digits
    public async Task AMalformedAddress_IsRefusedBeforeAnythingIsSent(string given)
    {
        // The DLL's read handlers read malformed hex as 0 and answer "not found": the model would conclude the object
        // does not exist.
        var game = new FakeGame();
        var (payload, result) = await Call(game, "read_object", new JsonObject { ["addr"] = given });
        Assert.True(result.IsError);
        Assert.Contains("addr", payload!["error"]!.GetValue<string>());
        Assert.DoesNotContain("get_object", game.Commands);
    }

    [Fact]
    public async Task ReadMemory_ClampsTheSizeToItsSchemaBound()
    {
        var game = new FakeGame();
        await Call(game, "read_memory", new JsonObject { ["addr"] = "0x1000", ["size"] = 1_000_000 });
        Assert.Equal(4096, game.Sent.Last()["size"]!.GetValue<int>());
    }

    [Fact]
    public async Task FindInstances_NeedsAClassOrAName()
    {
        var game = new FakeGame();
        var (payload, result) = await Call(game, "read_find_instances", new JsonObject());
        Assert.True(result.IsError);
        Assert.Contains("class_name", payload!["error"]!.GetValue<string>());
        Assert.DoesNotContain("find_instances", game.Commands);
    }

    [Fact]
    public async Task ValueScanBegin_RefusesAnUnknownType_AndSendsOnlyNonDefaultFlags()
    {
        var game = new FakeGame();
        var (_, bad) = await Call(game, "read_value_scan_begin",
            new JsonObject { ["data_type"] = "Int33", ["value"] = "1" });
        Assert.True(bad.IsError);
        await Call(game, "read_value_scan_begin", new JsonObject { ["data_type"] = "Float", ["value"] = "3.5" });
        var req = game.Sent.Last();
        Assert.Equal("begin_value_scan", req["cmd"]!.GetValue<string>());
        Assert.Equal("Exact", req["scan_type"]!.GetValue<string>());
        Assert.False(req.ContainsKey("deadline_ms"));   // the DLL default
        Assert.False(req.ContainsKey("deep"));
        Assert.Equal(50, req["page_size"]!.GetValue<int>());
    }

    [Fact]
    public async Task PathFromRoot_RefusesAnUnknownRoot()
    {
        var game = new FakeGame();
        var (_, r) = await Call(game, "read_path_from_root",
            new JsonObject { ["target"] = "0x1000", ["root_kind"] = "moon" });
        Assert.True(r.IsError);
        Assert.DoesNotContain("find_path_from_gworld", game.Commands);
    }

    // ── The scan gate ───────────────────────────────────────────────────────────────────────────────────

    [Fact]
    public async Task OnAnUnscannedGame_AnObjectToolSaysToScan_AndSendsNothingThatWouldAnswerEmpty()
    {
        // A proxy-loaded game's object commands answer with zeros: "nothing there" would be a wrong answer.
        var game = new FakeGame { State = McpScanState.NotStarted };
        var (payload, result) = await Call(game, "read_search_objects", new JsonObject { ["query"] = "Pawn" });
        Assert.True(result.IsError);
        Assert.Contains("scan_start", payload!["error"]!.GetValue<string>());
        Assert.DoesNotContain("search_objects", game.Commands);

        // Running: the pool is published before the offsets are validated, so it is not yet a scanned game.
        game.State = McpScanState.Running;
        (payload, _) = await Call(game, "read_search_objects", new JsonObject { ["query"] = "Pawn" });
        Assert.Contains("still running", payload!["error"]!.GetValue<string>());

        game.State = McpScanState.FoundNothing;
        (payload, _) = await Call(game, "read_search_objects", new JsonObject { ["query"] = "Pawn" });
        Assert.Contains("Extra Scan", payload!["error"]!.GetValue<string>());
        Assert.DoesNotContain("search_objects", game.Commands);
    }

    [Fact]
    public async Task ObjectTools_AskForTheScanCheck_AndReadMemoryDoesNot()
    {
        var game = new FakeGame();
        await Call(game, "read_search_objects", new JsonObject { ["query"] = "A" });
        Assert.Equal(1, game.ScanChecks);
        await Call(game, "read_memory", new JsonObject { ["addr"] = "0x1000" });
        Assert.Equal(1, game.ScanChecks);
    }

    [Fact]
    public async Task ReadMemory_NeedsNoScan()
    {
        var game = new FakeGame { State = McpScanState.NotStarted };
        var (_, r) = await Call(game, "read_memory", new JsonObject { ["addr"] = "0x1000" });
        Assert.False(r.IsError);
        Assert.Contains("read_mem", game.Commands);
    }

    [Theory]
    [InlineData("Ready", "already_scanned")]
    [InlineData("Running", "in_progress")]
    public async Task ScanStart_OnAGameScannedOrBeingScanned_StartsNothing(string state, string key)
    {
        // Another client (the UI) has scanned or is scanning: a second scan would clear the name cache it is using.
        var game = new FakeGame { State = Enum.Parse<McpScanState>(state) };
        var (payload, result) = await Call(game, "scan_start");
        Assert.False(result.IsError);
        Assert.True(payload![key]!.GetValue<bool>());
        Assert.DoesNotContain("trigger_scan", game.Commands);
    }

    [Fact]
    public async Task ScanStart_OnAGameWhoseScanFoundNothing_Refuses_RatherThanLoop()
    {
        // A finished scan that found no pool reads as "not scanned" by its pointers alone; scanning again would only
        // clear the shared name cache, every time.
        var game = new FakeGame { State = McpScanState.FoundNothing };
        var (payload, result) = await Call(game, "scan_start");
        Assert.True(result.IsError);
        Assert.Contains("Extra Scan", payload!["error"]!.GetValue<string>());
        Assert.DoesNotContain("trigger_scan", game.Commands);
    }

    [Fact]
    public async Task ScanStart_OnAnUnscannedGame_StartsTheScan_AndSaysToPoll()
    {
        var game = new FakeGame { State = McpScanState.NotStarted };
        game.Answers["trigger_scan"] = _ => new JsonObject { ["started"] = true };
        var (payload, result) = await Call(game, "scan_start");
        Assert.Contains("trigger_scan", game.Commands);
        Assert.True(payload!["started"]!.GetValue<bool>());
        Assert.Contains("read_status", result.Note);
    }

    // ── What the tools hand back ────────────────────────────────────────────────────────────────────────

    [Fact]
    public async Task AReply_LosesItsEnvelopeAndTheUiTimings()
    {
        var game = new FakeGame();
        game.Answers["get_object"] = _ => new JsonObject { ["name"] = "PC" };
        var (payload, _) = await Call(game, "read_object", new JsonObject { ["addr"] = "0x1000" });
        var obj = payload!.AsObject();
        Assert.Equal("PC", obj["name"]!.GetValue<string>());
        Assert.False(obj.ContainsKey("id") || obj.ContainsKey("ok") || obj.ContainsKey("_t_read_ms"));
    }

    [Fact]
    public async Task ADllRefusal_IsAToolErrorCarryingTheDllsText()
    {
        var game = new FakeGame();
        game.Answers["find_object"] = _ => new JsonObject { ["ok"] = false, ["error"] = "Object not found" };
        var (payload, result) = await Call(game, "read_find_object", new JsonObject { ["path"] = "/Game/X" });
        Assert.True(result.IsError);
        Assert.Contains("Object not found", payload!["error"]!.GetValue<string>());
    }

    [Fact]
    public async Task ANoticeOwedByTheConnection_RidesTheNextReply()
    {
        var game = new FakeGame { PendingNotice = "reconnected" };
        var (_, result) = await Call(game, "read_object", new JsonObject { ["addr"] = "0x1000" });
        Assert.Contains("reconnected", result.Note);
        Assert.Null(game.TakeNotice());
    }

    [Fact]
    public async Task RefineValueScan_PassesCaseSensitiveAgain_SinceTheSessionDoesNotKeepIt()
    {
        var game = new FakeGame();
        await Call(game, "read_value_scan_refine", new JsonObject
        {
            ["session_id"] = 7, ["scan_type"] = "Exact", ["value"] = "Sword", ["case_sensitive"] = true,
        });
        Assert.True(game.Sent.Last()["case_sensitive"]!.GetValue<bool>());
    }

    [Fact]
    public async Task ListClasses_WithoutAFilter_StillFetchesAll_SinceTheDllCutsBeforeItSorts()
    {
        var game = new FakeGame();
        game.Answers["list_classes"] = _ => new JsonObject
        {
            ["classes"] = new JsonArray(Enumerable.Range(0, 30).Select(i => (JsonNode)new JsonObject
            {
                ["class_name"] = "C" + i,
            }).ToArray()),
        };
        var (payload, _) = await Call(game, "read_list_classes", new JsonObject { ["limit"] = 7 });
        Assert.Equal(Constants.MaxSearchCap, game.Sent.Last()["limit"]!.GetValue<int>());
        var kept = payload!["classes"]!.AsArray();
        Assert.Equal(7, kept.Count);
        Assert.Equal("C0", kept[0]!["class_name"]!.GetValue<string>());   // the DLL's order: best score first
        Assert.True(payload["truncated"]!.GetValue<bool>());
    }

    [Fact]
    public async Task ReadInstance_NameFilter_KeepsFieldsMatchingEveryWord()
    {
        var game = new FakeGame();
        game.Answers["walk_instance"] = _ => new JsonObject
        {
            ["fields"] = new JsonArray(
                new JsonObject { ["name"] = "AcknowledgedPawn" }, new JsonObject { ["name"] = "PawnHealth" },
                new JsonObject { ["name"] = "Health" }, new JsonObject { ["name"] = "MaxPawnHealth" }),
        };
        var (payload, _) = await Call(game, "read_instance",
            new JsonObject { ["addr"] = "0x1000", ["name_filter"] = "health pawn" });
        var names = payload!["fields"]!.AsArray().Select(f => f!["name"]!.GetValue<string>()).ToArray();
        Assert.Equal(["PawnHealth", "MaxPawnHealth"], names);
    }

    [Fact]
    public async Task ReadClass_NameFilter_ReachesTheClassFields()
    {
        var game = new FakeGame();
        game.Answers["walk_class"] = _ => new JsonObject
        {
            ["class"] = new JsonObject
            {
                ["name"] = "C",
                ["fields"] = new JsonArray(new JsonObject { ["name"] = "Speed" }, new JsonObject { ["name"] = "Mass" }),
            },
        };
        var (payload, _) = await Call(game, "read_class", new JsonObject { ["addr"] = "0x1000", ["name_filter"] = "spe" });
        Assert.Single(payload!["class"]!["fields"]!.AsArray());
    }

    [Fact]
    public async Task ListClasses_WithAFilter_AsksForEverything_ThenFiltersAndCuts()
    {
        // The DLL's own limit would cut the list before any name is looked at.
        var game = new FakeGame();
        game.Answers["list_classes"] = _ => new JsonObject
        {
            ["classes"] = new JsonArray(Enumerable.Range(0, 30).Select(i => (JsonNode)new JsonObject
            {
                ["class_name"] = i % 3 == 0 ? $"BP_Enemy{i}_C" : $"Other{i}",
            }).ToArray()),
        };
        var (payload, _) = await Call(game, "read_list_classes",
            new JsonObject { ["name_filter"] = "enemy", ["limit"] = 4 });
        Assert.Equal(Constants.MaxSearchCap, game.Sent.Last()["limit"]!.GetValue<int>());
        Assert.Equal(4, payload!["classes"]!.AsArray().Count);
        Assert.Equal(10, payload["matched"]!.GetValue<int>());
        Assert.True(payload["truncated"]!.GetValue<bool>());
    }

    [Fact]
    public async Task ListFunctions_WithoutAFilter_PassesTheLimitThrough()
    {
        // Every function of a large game is megabytes: without a filter the DLL's own limit applies.
        var game = new FakeGame();
        game.Answers["list_all_functions"] = _ => new JsonObject { ["functions"] = new JsonArray() };
        await Call(game, "read_list_functions", new JsonObject { ["limit"] = 7 });
        Assert.Equal(7, game.Sent.Last()["limit"]!.GetValue<int>());
    }

    [Fact]
    public async Task ListEnums_IsCutHere_SinceTheDllReturnsThemAll()
    {
        var game = new FakeGame();
        game.Answers["list_enums"] = _ => new JsonObject
        {
            ["enums"] = new JsonArray(Enumerable.Range(0, 80).Select(i => (JsonNode)new JsonObject
            {
                ["name"] = "E" + i,
            }).ToArray()),
        };
        var (payload, _) = await Call(game, "read_list_enums");
        Assert.False(game.Sent.Last().ContainsKey("limit"));
        Assert.Equal(50, payload!["enums"]!.AsArray().Count);
        Assert.Equal(80, payload["matched"]!.GetValue<int>());
    }

    [Fact]
    public async Task ReadStatus_OnAnUnscannedGame_AddsTheScanStatus_AndSaysWhatToDo()
    {
        var game = new FakeGame { State = McpScanState.NotStarted };
        var (payload, result) = await Call(game, "read_status");
        Assert.False(payload!["scanned"]!.GetValue<bool>());
        Assert.NotNull(payload["scan"]);
        Assert.Contains("scan_start", result.Note);

        game.State = McpScanState.Running;
        (payload, result) = await Call(game, "read_status");
        Assert.False(payload!["scanned"]!.GetValue<bool>());
        Assert.Contains("still running", result.Note);

        game.State = McpScanState.Ready;
        (payload, result) = await Call(game, "read_status");
        Assert.True(payload!["scanned"]!.GetValue<bool>());
        Assert.False(payload.AsObject().ContainsKey("scan"));
    }

    [Fact]
    public async Task ReadGames_ListsWithoutTouchingThePipe()
    {
        var game = new FakeGame();
        var (payload, _) = await Call(game, "read_games");
        Assert.Equal(4242, payload!["games"]![0]!["pid"]!.GetValue<int>());
        Assert.Empty(game.Sent);
    }

    // ── The write tools ─────────────────────────────────────────────────────────────────────────────────

    private static readonly HashSet<string> HoldCommands =
    [
        "set_god_mode", "set_movement_multiplier", "reset_movement", "set_gravity_direction",
        "reset_gravity_direction", "set_time_dilation", "reset_time_dilation", "set_debug_camera", "fly_set",
        "set_foreground_lock", "force_field", "reset_field",
    ];

    [Fact]
    public async Task EveryChangeToAHold_CarriesIfFree()
    {
        // The DLL refuses an if_free change to another's hold under the hold's own lock; a request without it
        // would replace or end what the user holds.
        int seen = 0;
        foreach (var t in Catalog().Where(t => t.Name.StartsWith("write_", StringComparison.Ordinal)))
        {
            foreach (var args in new[] { ArgsFromSchema(t.InputSchema), WithReset(ArgsFromSchema(t.InputSchema)) })
            {
                var game = new FakeGame();
                await Call(game, t.Name, args);
                foreach (var r in game.Sent.Where(r => HoldCommands.Contains(r["cmd"]!.GetValue<string>())))
                {
                    seen++;
                    Assert.True(r["if_free"]?.GetValue<bool>() == true, $"{t.Name} sent {r["cmd"]} without if_free");
                }
            }
        }
        Assert.True(seen >= HoldCommands.Count, $"only {seen} hold changes were driven");
    }

    private static JsonObject WithReset(JsonObject args)
    {
        if (args.ContainsKey("reset")) args["reset"] = true;
        return args;
    }

    [Fact]
    public async Task AWriteToAnOlderDll_IsRefused_BeforeAnythingIsSent()
    {
        // A DLL before Constants.McpMinDllBuildForWrites ignores if_free and keep_undo.
        var game = new FakeGame { DllBuild = Constants.McpMinDllBuildForWrites - 1 };
        var (payload, result) = await Call(game, "write_god_mode", new JsonObject { ["enable"] = true });
        Assert.True(result.IsError);
        Assert.Contains("older than", payload!["error"]!.GetValue<string>());
        Assert.DoesNotContain("set_god_mode", game.Commands);
    }

    [Theory]
    [InlineData("write_fly", """{"enable":true}""", "fly_set")]
    [InlineData("write_foreground_lock", """{"enable":true}""", "set_foreground_lock")]
    [InlineData("write_see_through", """{"enable":true}""", "seethrough_set")]
    [InlineData("write_force_field", """{"class_name":"C","field_name":"f","kind":"bool","on":true}""", "force_field")]
    // An OFF that also changes a setting is not a release: the switch still refuses it.
    [InlineData("write_fly", """{"enable":false,"noclip":true}""", "fly_set")]
    public async Task AnExperimentalWrite_FollowsTheUisExperimentalSwitch(string tool, string argsJson, string cmd)
    {
        var off = new FakeGame();
        McpToolResult result;
        try
        {
            result = await Tool(tool, off, experimental: false)
                .Run(new McpArgs((JsonObject)JsonNode.Parse(argsJson)!), CancellationToken.None);
        }
        catch (McpToolError e) { result = McpToolResult.Fail(e.Message); }
        Assert.True(result.IsError);
        Assert.Contains("experimental", result.Payload["error"]!.GetValue<string>());
        Assert.Empty(off.Sent);

        var on = new FakeGame();
        await Call(on, tool, (JsonObject)JsonNode.Parse(argsJson)!);
        Assert.Contains(cmd, on.Commands);
    }

    /// <summary>[MCP-RELEASE-EXPERIMENTAL-OFF] A description saying Fly is refused while experimental features are off
    /// would have a model tell the user it cannot turn its own Fly off. Each experimental tool with an OFF says the OFF
    /// still works.</summary>
    [Theory]
    [InlineData("write_fly")]
    [InlineData("write_foreground_lock")]
    [InlineData("write_see_through")]
    [InlineData("write_force_field_reset")]
    public void AnExperimentalToolWithARelease_SaysTheReleaseStillWorks(string tool)
    {
        string d = Catalog().Single(t => t.Name == tool).Description;
        Assert.DoesNotContain("or while the UI's experimental features are off.", d);
        Assert.Matches(@"(is not|also while the UI's experimental features are off)", d);
    }

    /// <summary>[MCP-RELEASE-EXPERIMENTAL-OFF] The switch must not refuse the AI's own release: after the user turns
    /// experimental features off, a force-field job the AI holds (the untick tears down Fly, See-through, Keep Foreground
    /// and the Stealth card's hold, not it) would keep running with the AI unable to end it -- against "turning off or
    /// resetting what this server holds still works". A release ends only what this server holds (the gate checks that
    /// at the send), so the switch lets it through.</summary>
    [Theory]
    [InlineData("write_force_field_reset", """{"class_name":"C","field_name":"f"}""", "reset_field")]
    [InlineData("write_fly", """{"enable":false}""", "fly_set")]
    [InlineData("write_foreground_lock", """{"enable":false}""", "set_foreground_lock")]
    [InlineData("write_see_through", """{"enable":false}""", "seethrough_set")]
    public async Task AnAisReleaseOfItsOwnHold_WorksWhileTheExperimentalSwitchIsOff(string tool, string argsJson,
        string cmd)
    {
        var game = new FakeGame();
        McpToolResult result;
        try
        {
            result = await Tool(tool, game, experimental: false)
                .Run(new McpArgs((JsonObject)JsonNode.Parse(argsJson)!), CancellationToken.None);
        }
        catch (McpToolError e) { result = McpToolResult.Fail(e.Message); }
        Assert.False(result.IsError, result.IsError ? result.Payload["error"]?.GetValue<string>() : null);
        Assert.Contains(cmd, game.Commands);
    }

    [Theory]
    [InlineData("client", 4321, false, "the UE5DumpUI window or another program (pid 4321)")]
    [InlineData("client", 777, true, "another AI session (pid 777)")]
    [InlineData("ce", 0, false, "a Cheat Engine record")]
    [InlineData("none", 0, false, "recorded no owner")]
    public async Task AHoldSomeoneElseHolds_IsNotChanged_AndTheHolderIsNamed(string kind, int pid, bool background,
        string named)
    {
        var game = new FakeGame();
        var holder = new JsonObject { ["kind"] = kind, ["you"] = false };
        if (pid != 0) { holder["pid"] = pid; holder["background"] = background; }
        game.Answers["set_god_mode"] = _ => new JsonObject { ["code"] = -20, ["hold"] = "god_mode", ["holder"] = holder };
        var (payload, result) = await Call(game, "write_god_mode", new JsonObject { ["enable"] = false });
        Assert.True(result.IsError);
        string text = payload!["error"]!.GetValue<string>();
        Assert.Contains("Not changed: god_mode is held by", text);
        Assert.Contains(named, text);
    }

    [Fact]
    public async Task AModulesRefusal_IsAnError_WithItsCode()
    {
        var game = new FakeGame();
        game.Answers["set_debug_camera"] = _ => new JsonObject { ["state"] = -17 };
        game.Answers["set_god_mode"] = _ => new JsonObject { ["state"] = -3, ["code"] = -3 };
        var (_, r) = await Call(game, "write_god_mode", new JsonObject { ["enable"] = true });
        Assert.True(r.IsError);
        Assert.Contains("code -3", r.Note);
    }

    [Fact]
    public async Task Teleport_GoesToExplicitCoordinates_KeepsTheUndoPoint_AndSaysWhereItLeft()
    {
        var game = new FakeGame();
        game.Answers["teleport_get_pose"] = _ => new JsonObject
        {
            ["x"] = 10.0, ["y"] = 20.0, ["z"] = 30.0, ["yaw"] = 90.0, ["map"] = "ThirdPersonMap",
        };
        game.Answers["teleport_recall_marker"] = _ => new JsonObject { ["code"] = 0, ["tier"] = 1 };
        var (payload, result) = await Call(game, "write_teleport",
            new JsonObject { ["x"] = 1.0, ["y"] = 2.0, ["z"] = 3.0 });
        Assert.False(result.IsError);
        var req = game.Sent.Single(r => r["cmd"]!.GetValue<string>() == "teleport_recall_marker");
        Assert.True(req["keep_undo"]!.GetValue<bool>());
        Assert.False(req.ContainsKey("slot"));
        Assert.Equal(3.0, req["z"]!.GetValue<double>());
        Assert.Equal(30.0, payload!["from"]!["z"]!.GetValue<double>());
        Assert.Equal("ThirdPersonMap", payload["from"]!["map"]!.GetValue<string>());
    }

    [Fact]
    public async Task ForceField_DoesNotOffer_ClearingAnObjectPointer()
    {
        // object_null cannot be undone.
        var game = new FakeGame();
        var (_, r) = await Call(game, "write_force_field",
            new JsonObject { ["class_name"] = "C", ["field_name"] = "f", ["kind"] = "object_null" });
        Assert.True(r.IsError);
        Assert.DoesNotContain("force_field", game.Commands);
    }


    [Fact]
    public async Task WriteMovement_Reset_SendsTheReset_NotAMultiplier()
    {
        var game = new FakeGame();
        await Call(game, "write_movement", new JsonObject { ["knob"] = "jump", ["reset"] = true });
        var req = game.Sent.Last();
        Assert.Equal("reset_movement", req["cmd"]!.GetValue<string>());
        Assert.Equal("jump", req["knob"]!.GetValue<string>());
        Assert.False(req.ContainsKey("multiplier"));
    }

    // ── write_memory, write_invoke, and the debug camera's answers ───────────────────────────────────────────

    [Fact]
    public async Task WriteMemory_SendsTheBytesItRead_AndReturnsBeforeAndAfter()
    {
        var game = new FakeGame();
        game.Answers["write_mem"] = _ => new JsonObject { ["before"] = "05000000" };
        game.Answers["read_mem"] = _ => new JsonObject { ["bytes"] = "0A000000" };
        var (payload, result) = await Call(game, "write_memory",
            new JsonObject { ["addr"] = "7ff600001000", ["bytes"] = "0a 00 00 00", ["expect"] = "0x05000000" });
        Assert.False(result.IsError);
        var req = game.Sent.Single(r => r["cmd"]!.GetValue<string>() == "write_mem");
        Assert.Equal("0x7FF600001000", req["addr"]!.GetValue<string>());
        Assert.Equal("0A000000", req["bytes"]!.GetValue<string>());
        Assert.Equal("05000000", req["expect"]!.GetValue<string>());
        Assert.Equal("05000000", payload!["before"]!.GetValue<string>());
        Assert.Equal("0A000000", payload["after"]!.GetValue<string>());
    }

    [Theory]
    [InlineData("0A000000", "05", "as many bytes")]
    [InlineData("0A0", "050", "two digits")]
    public async Task WriteMemory_RefusesMismatchedOrMalformedBytes_BeforeSending(string bytes, string expect, string says)
    {
        var game = new FakeGame();
        var (payload, result) = await Call(game, "write_memory",
            new JsonObject { ["addr"] = "0x1000", ["bytes"] = bytes, ["expect"] = expect });
        Assert.True(result.IsError);
        Assert.Contains(says, payload!["error"]!.GetValue<string>());
        Assert.DoesNotContain("write_mem", game.Commands);
    }

    [Fact]
    public async Task WriteMemory_RefusesMoreThan4KB()
    {
        var game = new FakeGame();
        string big = new('0', 2 * 4097);
        var (_, result) = await Call(game, "write_memory",
            new JsonObject { ["addr"] = "0x1000", ["bytes"] = big, ["expect"] = big });
        Assert.True(result.IsError);
        Assert.DoesNotContain("write_mem", game.Commands);
    }

    [Fact]
    public async Task WriteMemory_ThroughADllBeforeD23_IsRefused()
    {
        // A DLL below McpMinDllBuildForRawWrites lets write_mem patch code and ignores expect.
        var game = new FakeGame { DllBuild = Constants.McpMinDllBuildForRawWrites - 1 };
        var (_, result) = await Call(game, "write_memory",
            new JsonObject { ["addr"] = "0x1000", ["bytes"] = "00", ["expect"] = "01" });
        Assert.True(result.IsError);
        Assert.DoesNotContain("write_mem", game.Commands);
        Assert.Equal(["get_pointers"], game.Commands);
    }

    [Fact]
    public async Task WriteMemory_ChangedSinceRead_SaysWhatIsThere()
    {
        var game = new FakeGame();
        game.Answers["write_mem"] = _ => new JsonObject
        {
            ["ok"] = false, ["error"] = "Not written: the memory at 0x1000 changed since it was read", ["code"] = -23,
            ["current"] = "07000000",
        };
        var (payload, result) = await Call(game, "write_memory",
            new JsonObject { ["addr"] = "0x1000", ["bytes"] = "0A000000", ["expect"] = "05000000" });
        Assert.True(result.IsError);
        Assert.Equal("07000000", payload!["current"]!.GetValue<string>());
        Assert.DoesNotContain("read_mem", game.Commands);
    }

    private static JsonObject Fn(string name, params JsonObject[] parms)
    {
        var arr = new JsonArray();
        foreach (var p in parms) arr.Add(p);
        return new JsonObject { ["name"] = name, ["params"] = arr };
    }

    private static JsonObject Parm(string name, string type, int size, int offset, bool ret = false, bool outp = false)
        => new() { ["name"] = name, ["type"] = type, ["size"] = size, ["offset"] = offset, ["ret"] = ret,
                   ["out"] = outp || ret, ["parm"] = true };

    private static FakeGame InvokeGame(params JsonObject[] functions)
    {
        var game = new FakeGame();
        var arr = new JsonArray();
        foreach (var f in functions) arr.Add(f);
        game.Answers["walk_functions"] = _ => new JsonObject { ["functions"] = arr.DeepClone() };
        return game;
    }

    // ── Invoke grants ([MCP-WRITE-GRANTS-2026-11-14] §4.4) ──────────────────────────────────────────────

    private const string ActorPath = "//Script/Engine/Actor";
    private const string HiddenFull = ActorPath + ".SetActorHiddenInGame";

    /// <summary>A function as walk_functions sends it, with its full name and flags (BlueprintCallable, Native,
    /// Public by default).</summary>
    private static JsonObject FnFull(string name, long flags = 0x04020401, params JsonObject[] parms)
    {
        var f = Fn(name, parms);
        f["full"] = ActorPath + "." + name;
        f["flags"] = (uint)flags;   // as ParseFunctions reads it; a reply parsed from text converts either way
        return f;
    }

    private static JsonObject TypedParm(string name, string type, string structType = "", string objClass = "")
    {
        var p = Parm(name, type, 8, 0);
        if (structType.Length > 0) p["struct_type"] = structType;
        if (objClass.Length > 0) p["obj_class"] = objClass;
        return p;
    }

    /// <summary>A game whose DLL takes invoke grants, where //Script/Engine/Actor is the class of every object and has
    /// the given functions.</summary>
    private static FakeGame InvokeGrantGame(params JsonObject[] functions)
    {
        var game = InvokeGame(functions);
        game.DllBuild = Constants.McpMinDllBuildForInvokeGrants;
        game.Answers["find_object"] = _ => new JsonObject { ["addr"] = "0x7FF600002000", ["name"] = "Actor" };
        game.Answers["get_object"] = r => new JsonObject
        {
            ["class_addr"] = "0x7FF600002000", ["class"] = "Actor",
            ["full_name"] = r["addr"]!.GetValue<string>() == "0x7FF600002000" ? ActorPath : "//Game/Map/Actor_1",
        };
        return game;
    }

    private static JsonObject GrantArgs(string function = "SetActorHiddenInGame", string cls = ActorPath)
        => new() { ["function"] = function, ["class"] = cls, ["scope_ack"] = Constants.McpGrantAckInvoke };

    private static JsonObject HiddenCall() => new()
    {
        ["instance_addr"] = "0x1000", ["function"] = "SetActorHiddenInGame",
        ["params"] = new JsonObject { ["bNewHidden"] = true },
    };

    private static JsonObject HiddenFn() => FnFull("SetActorHiddenInGame", parms: Parm("bNewHidden", "BoolProperty", 1, 0));

    [Fact]
    public void TheInvokeGrant_StatesItsScope_WithTheFunctionFirst()
    {
        // The prompt shows the name and the arguments in order: the function before its class.
        var tool = Tool(Constants.McpGrantToolInvoke, new FakeGame());
        var props = tool.InputSchema["properties"]!.AsObject().Select(p => p.Key).ToList();
        Assert.True(props.IndexOf("function") >= 0 && props.IndexOf("function") < props.IndexOf("class")
                    && props.IndexOf("class") < props.IndexOf("scope_ack"), string.Join(",", props));
        Assert.Equal(Constants.McpGrantAckInvoke,
            tool.InputSchema["properties"]!["scope_ack"]!["enum"]![0]!.GetValue<string>());
        Assert.Equal(McpToolRole.Grant, tool.EffectiveRole);
        Assert.Equal(McpGrantKind.Invoke, tool.GrantKind);
        var granted = Tool(Constants.McpInvokeGrantedTool, new FakeGame());
        Assert.Equal(McpToolRole.GrantedInvoke, granted.EffectiveRole);
        Assert.Equal(McpGrantKind.Invoke, granted.GrantKind);
    }

    [Fact]
    public async Task TheInvokeGrant_GrantsAFunctionItsClassHas_AndReadGrantsNamesIt()
    {
        var game = InvokeGrantGame(HiddenFn());
        var (payload, result) = await Call(game, Constants.McpGrantToolInvoke, GrantArgs());
        Assert.False(result.IsError, payload?.ToJsonString());
        Assert.Equal(HiddenFull, payload!["function"]!.GetValue<string>());
        Assert.Contains(Constants.McpInvokeGrantedTool, payload["tools"]!.ToJsonString());
        Assert.Contains(game.Grants.List(), g => g.Kind == McpGrantKind.Invoke && g.Target == HiddenFull);
        Assert.DoesNotContain("invoke_function", game.Commands);

        var (grants, _) = await Call(game, "read_grants");
        Assert.Contains(grants!["grants"]!.AsArray(),
            g => g!["function"]?.GetValue<string>() == HiddenFull
                 && g["tool"]!.GetValue<string>() == Constants.McpGrantToolInvoke);
    }

    [Theory]
    [InlineData("SetActorHiddenInGame", "//Script/Engine/Pawn")]   // another class's path than the one found
    [InlineData("SetActorHidden", ActorPath)]                       // its class has no such function
    [InlineData("SetActorHiddenInGame", "Actor")]                    // a short name, not a path
    public async Task TheInvokeGrant_RefusesAFunctionItCannotFindExactly(string function, string cls)
    {
        var game = InvokeGrantGame(HiddenFn());
        var (_, result) = await Call(game, Constants.McpGrantToolInvoke, GrantArgs(function, cls));
        Assert.True(result.IsError);
        Assert.DoesNotContain(game.Grants.List(), g => g.Kind == McpGrantKind.Invoke);
    }

    // The case above with another class's path is refused by the later full-name match too, so it cannot pin the class
    // check alone. Here the path lookup lands on a class that does declare the function, by its own name, and only
    // the check of the object found refuses it.
    [Fact]
    public async Task TheInvokeGrant_ChecksTheClassItFound_ByItsOwnFullName()
    {
        var game = InvokeGrantGame(HiddenFn());
        game.Answers["get_object"] = _ => new JsonObject
        {
            ["class_addr"] = "0x7FF600002000", ["class"] = "Pawn", ["full_name"] = "//Script/Engine/Pawn",
        };
        var (payload, result) = await Call(game, Constants.McpGrantToolInvoke, GrantArgs());
        Assert.True(result.IsError);
        Assert.Contains("the object found there is //Script/Engine/Pawn", payload!["error"]!.GetValue<string>());
        Assert.DoesNotContain("walk_functions", game.Commands);
    }

    [Fact]
    public async Task TheInvokeGrant_RefusesAnOlderDll_AndAWrongAck()
    {
        var old = InvokeGrantGame(HiddenFn());
        old.DllBuild = Constants.McpMinDllBuildForInvokeGrants - 1;
        Assert.True((await Call(old, Constants.McpGrantToolInvoke, GrantArgs())).Result.IsError);
        var game = InvokeGrantGame(HiddenFn());
        var args = GrantArgs();
        args["scope_ack"] = "yes";
        Assert.True((await Call(game, Constants.McpGrantToolInvoke, args)).Result.IsError);
        Assert.DoesNotContain(game.Grants.List(), g => g.Kind == McpGrantKind.Invoke);
    }

    public static TheoryData<string, string> NotGrantable => new()
    {
        { "K2_DestroyActor", "{}" },                                                      // on the DLL's deny list
        { "ExecuteUbergraph_BP_Hero", "{}" },                                             // a family
        { "ServerFire", "{\"flags\":64}" },                                             // a network RPC
        { "OnGraph", "{\"flags\":32768}" },                                             // an event graph
        { "K2_ClearTimer", "{\"param\":[\"FunctionName\",\"StrProperty\"]}" },          // names a function
        { "BindDone", "{\"param\":[\"Done\",\"DelegateProperty\"]}" },                  // a delegate
        { "Delay", "{\"param\":[\"LatentInfo\",\"StructProperty\",\"LatentActionInfo\"]}" },   // latent
        { "SetLabel", "{\"param\":[\"Label\",\"TextProperty\"]}" },                     // an FText
    };

    [Theory]
    [MemberData(nameof(NotGrantable))]
    public async Task TheInvokeGrant_RefusesWhatTheAiMayNotCallOrCannotSee(string function, string shape)
    {
        var spec = JsonNode.Parse(shape)!.AsObject();
        long flags = spec["flags"] is { } f ? f.GetValue<long>() : 0x04020401;
        var parms = new List<JsonObject>();
        if (spec["param"] is JsonArray p)
            parms.Add(TypedParm(p[0]!.GetValue<string>(), p[1]!.GetValue<string>(),
                p.Count > 2 ? p[2]!.GetValue<string>() : ""));
        var game = InvokeGrantGame(FnFull(function, flags, parms.ToArray()));
        var (payload, result) = await Call(game, Constants.McpGrantToolInvoke, GrantArgs(function));
        Assert.True(result.IsError, function);
        Assert.Contains("write_invoke", payload!["error"]!.GetValue<string>());   // the per-call route stays
        Assert.DoesNotContain(game.Grants.List(), g => g.Kind == McpGrantKind.Invoke);
    }

    [Fact]
    public async Task WriteInvokeGranted_CallsTheGrantedFunction_InTheDllsGrantMode_WithoutAPrompt()
    {
        var game = InvokeGrantGame(HiddenFn());
        await Call(game, Constants.McpGrantToolInvoke, GrantArgs());
        var (payload, result) = await Call(game, Constants.McpInvokeGrantedTool, HiddenCall());
        Assert.False(result.IsError, payload?.ToJsonString());
        var sent = game.Sent.Single(r => r["cmd"]!.GetValue<string>() == "invoke_function");
        Assert.True(sent["grant"]!.GetValue<bool>());
        Assert.Equal(HiddenFull, sent["expect_func_full"]!.GetValue<string>());
        Assert.Equal("SetActorHiddenInGame", sent["func_name"]!.GetValue<string>());
        Assert.Equal(1, game.Grants.List().Single(g => g.Kind == McpGrantKind.Invoke).Uses);
        Assert.False(McpGrants.IsMarked(Tool(Constants.McpInvokeGrantedTool, game).EffectiveRole,
            McpHostDecision.Grants));
    }

    [Fact]
    public async Task WriteInvokeGranted_WithoutItsGrant_IsRefused_AndNoCallIsSent()
    {
        var game = InvokeGrantGame(HiddenFn(), FnFull("SetActorScale3D"));
        await Call(game, Constants.McpGrantToolInvoke, GrantArgs());
        var call = HiddenCall();
        call["function"] = "SetActorScale3D";
        call.Remove("params");
        var (payload, result) = await Call(game, Constants.McpInvokeGrantedTool, call);
        Assert.True(result.IsError);
        Assert.Contains(Constants.McpGrantToolInvoke, payload!["error"]!.GetValue<string>());
        Assert.DoesNotContain("invoke_function", game.Commands);
    }

    [Fact]
    public async Task WriteInvokeGranted_OnADllOlderThanTheGrantMode_IsRefused()
    {
        var game = InvokeGrantGame(HiddenFn());
        await Call(game, Constants.McpGrantToolInvoke, GrantArgs());
        game.DllBuild = Constants.McpMinDllBuildForInvokeGrants - 1;
        var (_, result) = await Call(game, Constants.McpInvokeGrantedTool, HiddenCall());
        Assert.True(result.IsError);
        Assert.DoesNotContain("invoke_function", game.Commands);
    }

    [Fact]
    public async Task WriteInvokeGranted_TheDllsRefusalUnderTheGrant_SaysWhy()
    {
        var game = InvokeGrantGame(HiddenFn());
        await Call(game, Constants.McpGrantToolInvoke, GrantArgs());
        game.Answers["invoke_function"] = _ => new JsonObject
        {
            ["ok"] = false, ["code"] = -28, ["func_full"] = HiddenFull,
            ["error"] = "Not invoked under the grant: SetActorHiddenInGame is not static, and the object is a class "
                        + "default or a template: a grant never calls one there",
        };
        var (payload, result) = await Call(game, Constants.McpInvokeGrantedTool, HiddenCall());
        Assert.True(result.IsError);
        string error = payload!["error"]!.GetValue<string>();
        Assert.Contains("class default or a template", error);
        Assert.Contains("write_invoke", error);
    }

    [Fact]
    public async Task RevokeGrants_EndsOneFunctionsGrant()
    {
        var game = InvokeGrantGame(HiddenFn(), FnFull("SetActorScale3D"));
        await Call(game, Constants.McpGrantToolInvoke, GrantArgs());
        await Call(game, Constants.McpGrantToolInvoke, GrantArgs("SetActorScale3D"));
        var (payload, result) = await Call(game, "revoke_grants",
            new JsonObject { ["kind"] = "invoke", ["function"] = HiddenFull });
        Assert.False(result.IsError, payload?.ToJsonString());
        Assert.Equal(1, payload!["revoked"]!.GetValue<int>());
        Assert.Single(game.Grants.List(), g => g.Kind == McpGrantKind.Invoke);
        Assert.Equal(2, game.Grants.List().Count(g => g.Kind != McpGrantKind.Invoke));   // the kind grants stand
    }

    [Fact]
    public async Task WriteInvoke_BuildsTheBufferByName_IfFree_OnTheObjectsClass_NeverDirect()
    {
        var game = InvokeGame(Fn("SetStats", Parm("Level", "IntProperty", 4, 0), Parm("Speed", "FloatProperty", 4, 4),
            Parm("bOn", "BoolProperty", 1, 8), Parm("Tag", "StrProperty", 16, 16)));
        var (_, result) = await Call(game, "write_invoke", new JsonObject
        {
            ["instance_addr"] = "0x7FF600001000", ["function"] = "setstats",
            ["params"] = new JsonObject { ["Level"] = 7, ["speed"] = 1.5, ["bOn"] = true, ["Tag"] = "hi" },
        });
        Assert.False(result.IsError);
        var req = game.Sent.Single(r => r["cmd"]!.GetValue<string>() == "invoke_function");
        Assert.Equal("SetStats", req["func_name"]!.GetValue<string>());          // the resolved name
        Assert.True(req["if_free"]!.GetValue<bool>());
        Assert.Equal("0x7FF600002000", req["expect_class_addr"]!.GetValue<string>());
        Assert.False(req.ContainsKey("direct_call"));
        Assert.False(req.ContainsKey("class_name"));
        string hex = req["params_hex"]!.GetValue<string>();
        Assert.StartsWith("07000000" + "0000C03F" + "01", hex);                 // 7, 1.5f, true
        var str = req["str_params"]!.AsArray().Single()!;
        Assert.Equal(16, str["off"]!.GetValue<int>());
        Assert.Equal("hi", str["text"]!.GetValue<string>());
    }

    [Fact]
    public async Task WriteInvoke_FollowsTheSuperChain_ForAnInheritedFunction()
    {
        var game = new FakeGame();
        game.Answers["walk_functions"] = r => r["addr"]!.GetValue<string>() == "0x7FF600002000"
            ? new JsonObject { ["functions"] = new JsonArray() }
            : new JsonObject { ["functions"] = new JsonArray(Fn("Jump")) };
        game.Answers["walk_class"] = _ => new JsonObject
        {
            ["class"] = new JsonObject { ["super_addr"] = "0x7FF600003000" },
        };
        var (_, result) = await Call(game, "write_invoke",
            new JsonObject { ["instance_addr"] = "0x1000", ["function"] = "Jump" });
        Assert.False(result.IsError);
        Assert.Contains("invoke_function", game.Commands);
    }

    [Fact]
    public async Task WriteInvoke_RefusesAnUnknownParameter_NamingTheRealOnes()
    {
        var game = InvokeGame(Fn("SetLevel", Parm("NewLevel", "IntProperty", 4, 0)));
        var (payload, result) = await Call(game, "write_invoke", new JsonObject
        {
            ["instance_addr"] = "0x1000", ["function"] = "SetLevel", ["params"] = new JsonObject { ["Lvl"] = 3 },
        });
        Assert.True(result.IsError);
        Assert.Contains("NewLevel", payload!["error"]!.GetValue<string>());
        Assert.DoesNotContain("invoke_function", game.Commands);
    }

    [Fact]
    public async Task WriteInvoke_RefusesAnOutOfRangeValue_RatherThanTruncateIt()
    {
        var game = InvokeGame(Fn("SetByte", Parm("B", "ByteProperty", 1, 0)));
        var (_, result) = await Call(game, "write_invoke", new JsonObject
        {
            ["instance_addr"] = "0x1000", ["function"] = "SetByte", ["params"] = new JsonObject { ["B"] = 9999 },
        });
        Assert.True(result.IsError);
        Assert.DoesNotContain("invoke_function", game.Commands);
    }

    /// <summary>As Fern answers: get_object reads whatever is there and always says ok (class_addr "0x0" for nothing);
    /// only find_by_address, backed by GObjects, tells a live object from anything else.</summary>
    private static void OnlyLiveObject(FakeGame game, string live)
    {
        game.Answers["get_object"] = _ => new JsonObject { ["class_addr"] = "0x7FF600002000" };
        game.Answers["find_by_address"] = r => r["addr"]!.GetValue<string>() == live
            ? new JsonObject { ["found"] = true, ["match_kind"] = "exact", ["addr"] = live }
            : new JsonObject { ["found"] = true, ["match_kind"] = "contains", ["addr"] = "0x7FF600009000" };
    }

    [Theory]
    [InlineData("0xDEAD", "must be a live object's address")]   // inside some object, or nothing: get_object answers
    [InlineData("-1", "pass its hex address")]                  // a negative number is no address
    [InlineData("BP_Player_C_0", "pass its hex address")]       // a name is not looked up
    public async Task WriteInvoke_AnObjectParameter_MustBeALiveObjectsAddress(string target, string says)
    {
        var game = InvokeGame(Fn("SetTarget", Parm("Target", "ObjectProperty", 8, 0)));
        OnlyLiveObject(game, "0x1000");
        var (payload, result) = await Call(game, "write_invoke", new JsonObject
        {
            ["instance_addr"] = "0x1000", ["function"] = "SetTarget", ["params"] = new JsonObject { ["Target"] = target },
        });
        Assert.True(result.IsError);
        Assert.Contains(says, payload!["error"]!.GetValue<string>());
        Assert.DoesNotContain("invoke_function", game.Commands);
    }

    /// <summary>A game whose objects have classes: 0x3000 a Widget (no super), 0x4000 a BP_Enemy_C, which derives from
    /// Character and then Actor; get_object and walk_class answer as Fern does.</summary>
    private static FakeGame ClassedGame(JsonObject fn)
    {
        var game = InvokeGame(fn);
        var classOf = new Dictionary<string, (string Addr, string Name)>
        {
            ["0x1000"] = ("0x7FF600002000", "C"),
            ["0x3000"] = ("0x7FF600007000", "Widget"),
            ["0x4000"] = ("0x7FF600008000", "BP_Enemy_C"),
            // A class object: BP_Enemy_C's own class is a BlueprintGeneratedClass, which derives from Class.
            ["0x7FF600008000"] = ("0x7FF60000B000", "BlueprintGeneratedClass"),
            // An object whose class's walk the DLL refuses (an empty layout): its chain cannot be read.
            ["0x5000"] = ("0x7FF60000D000", "Unwalkable"),
        };
        var supers = new Dictionary<string, (string Name, string Super)>
        {
            ["0x7FF600002000"] = ("C", "0x0"),
            ["0x7FF600007000"] = ("Widget", "0x0"),
            ["0x7FF600008000"] = ("BP_Enemy_C", "0x7FF600009000"),
            ["0x7FF600009000"] = ("Character", "0x7FF60000A000"),
            ["0x7FF60000A000"] = ("Actor", "0x0"),
            ["0x7FF60000B000"] = ("BlueprintGeneratedClass", "0x7FF60000C000"),
            ["0x7FF60000C000"] = ("Class", "0x0"),
            ["0x7FF60000D000"] = ("", "0x0"),
        };
        game.Answers["get_object"] = r => classOf.TryGetValue(r["addr"]!.GetValue<string>(), out var c)
            ? new JsonObject { ["class_addr"] = c.Addr, ["class"] = c.Name }
            : new JsonObject { ["class_addr"] = "0x0" };
        game.Answers["walk_class"] = r => supers.TryGetValue(r["addr"]!.GetValue<string>(), out var k)
            ? new JsonObject { ["class"] = new JsonObject { ["name"] = k.Name, ["super_addr"] = k.Super } }
            : new JsonObject();
        return game;
    }

    private static JsonObject ActorParm(string type = "ObjectProperty", string objClass = "Actor")
    {
        var p = Parm("Target", type, 8, 0);
        p["obj_class"] = objClass;
        return p;
    }

    private static JsonObject TargetCall(string target) => new()
    {
        ["instance_addr"] = "0x1000", ["function"] = "SetTarget", ["params"] = new JsonObject { ["Target"] = target },
    };

    [Theory]
    [InlineData("ClassProperty", "0x4000", false)]           // an actor where a class is declared: refused
    [InlineData("ClassProperty", "0x7FF600008000", true)]    // a Blueprint class object: its own class derives from Class
    [InlineData("SoftClassProperty", "0x4000", false)]
    public async Task WriteInvoke_AClassParameter_TakesAClassObjectOnly(string type, string target, bool runs)
    {
        // A class parameter's declared class (its PropertyClass) is Class, which every class object's own class derives
        // from: an instance or a class default there would be read at UClass offsets.
        var game = ClassedGame(Fn("SetTarget", ActorParm(type, "Class")));
        var (payload, result) = await Call(game, "write_invoke", TargetCall(target));
        Assert.Equal(!runs, result.IsError);
        Assert.Equal(runs, game.Commands.Contains("invoke_function"));
        if (!runs) Assert.Contains("does not derive", payload!["error"]!.GetValue<string>());
    }

    [Fact]
    public async Task WriteInvoke_AnObjectWhoseClassChainCannotBeRead_IsRefused_WithoutClaimingItsKind()
    {
        // The chain stopping at an unwalkable class is no verdict: the refusal must not tell the AI its object is of the
        // wrong kind.
        var game = ClassedGame(Fn("SetTarget", ActorParm()));
        var (payload, result) = await Call(game, "write_invoke", TargetCall("0x5000"));
        Assert.True(result.IsError);
        string error = payload!["error"]!.GetValue<string>();
        Assert.Contains("could not be read", error);
        Assert.DoesNotContain("does not derive", error);
        Assert.DoesNotContain("invoke_function", game.Commands);
    }

    [Fact]
    public async Task WriteInvoke_AnObjectParameterDeclaredAsObject_TakesAnyLiveObject_WithoutWalkingItsClass()
    {
        // Every live GObjects entry is a UObject: a WorldContextObject needs no class walk.
        var game = ClassedGame(Fn("SetTarget", ActorParm("ObjectProperty", "Object")));
        var (payload, result) = await Call(game, "write_invoke", TargetCall("0x3000"));
        Assert.False(result.IsError, payload?.ToJsonString());
        Assert.DoesNotContain("walk_class", game.Commands);
        Assert.Contains("invoke_function", game.Commands);
    }

    [Theory]
    [InlineData("ObjectProperty")]
    [InlineData("WeakObjectProperty")]
    [InlineData("SoftObjectProperty")]
    public async Task WriteInvoke_AnObjectOfAnotherClassThanDeclared_IsRefused(string type)
    {
        // [INVOKE-OBJECT-PARAM-CLASS] A native function handed an object of another class calls through its vtable as if
        // it were the declared one.
        var game = ClassedGame(Fn("SetTarget", ActorParm(type)));
        var (payload, result) = await Call(game, "write_invoke", new JsonObject
        {
            ["instance_addr"] = "0x1000", ["function"] = "SetTarget", ["params"] = new JsonObject { ["Target"] = "0x3000" },
        });
        Assert.True(result.IsError, payload?.ToJsonString());
        string error = payload!["error"]!.GetValue<string>();
        Assert.Contains("Widget", error);
        Assert.Contains("Actor", error);
        Assert.DoesNotContain("invoke_function", game.Commands);
    }

    [Fact]
    public async Task WriteInvoke_AnObjectOfASubclassOfTheDeclaredClass_IsPassed()
    {
        var game = ClassedGame(Fn("SetTarget", ActorParm()));
        var (payload, result) = await Call(game, "write_invoke", new JsonObject
        {
            ["instance_addr"] = "0x1000", ["function"] = "SetTarget", ["params"] = new JsonObject { ["Target"] = "0x4000" },
        });
        Assert.False(result.IsError, payload?.ToJsonString());
        Assert.Contains("invoke_function", game.Commands);
    }

    [Fact]
    public async Task WriteInvoke_AnInterfaceParameter_IsNotHeldToItsPropertyClass()
    {
        // An interface parameter's property class is the interface, which an object implements rather than derives from:
        // it is held to liveness only.
        var game = ClassedGame(Fn("SetTarget", ActorParm("InterfaceProperty")));
        var (payload, result) = await Call(game, "write_invoke", TargetCall("0x3000"));
        Assert.False(result.IsError, payload?.ToJsonString());
        Assert.Contains("invoke_function", game.Commands);
    }

    private static JsonObject StructParm(string name, int size, params (string Name, string Type, int Offset, int Size)[] fields)
    {
        var p = Parm(name, "StructProperty", size, 0);
        p["struct_type"] = "MyStruct";
        var arr = new JsonArray();
        foreach (var f in fields)
            arr.Add(new JsonObject { ["name"] = f.Name, ["type"] = f.Type, ["offset"] = f.Offset, ["size"] = f.Size });
        p["struct_fields"] = arr;
        return p;
    }

    [Fact]
    public async Task WriteInvoke_AnFTextInsideAStruct_IsRefused_EvenWithTheStructLeftOut()
    {
        var game = InvokeGame(Fn("SetQuest", StructParm("Info", 32, ("Title", "TextProperty", 0, 24), ("Id", "IntProperty", 24, 4))));
        var (payload, result) = await Call(game, "write_invoke",
            new JsonObject { ["instance_addr"] = "0x1000", ["function"] = "SetQuest" });
        Assert.True(result.IsError);
        Assert.Contains("Info.Title", payload!["error"]!.GetValue<string>());
        Assert.DoesNotContain("invoke_function", game.Commands);
    }

    [Fact]
    public async Task WriteInvoke_AnObjectFieldOfAStruct_MustBeALiveObject()
    {
        var game = InvokeGame(Fn("ApplyDamage", StructParm("Info", 16, ("Instigator", "ObjectProperty", 0, 8), ("Amount", "FloatProperty", 8, 4))));
        OnlyLiveObject(game, "0x1000");
        var (payload, result) = await Call(game, "write_invoke", new JsonObject
        {
            ["instance_addr"] = "0x1000", ["function"] = "ApplyDamage",
            ["params"] = new JsonObject { ["Info"] = new JsonObject { ["Instigator"] = "0x12345678", ["Amount"] = 10 } },
        });
        Assert.True(result.IsError);
        Assert.Contains("Info.Instigator", payload!["error"]!.GetValue<string>());
        Assert.DoesNotContain("invoke_function", game.Commands);
    }

    [Theory]
    [InlineData("FloatProperty", 4, "1e39", "float")]   // would reach the game as infinity
    public async Task WriteInvoke_AValueItsTypeCannotHold_IsRefused(string type, int size, string value, string says)
    {
        var game = InvokeGame(Fn("F", Parm("P", type, size, 0)));
        var (payload, result) = await Call(game, "write_invoke", new JsonObject
        {
            ["instance_addr"] = "0x1000", ["function"] = "F", ["params"] = new JsonObject { ["P"] = JsonNode.Parse(value) },
        });
        Assert.True(result.IsError);
        Assert.Contains(says, payload!["error"]!.GetValue<string>());
    }

    [Fact]
    public async Task WriteInvoke_ADecimalAboveLongMax_IsWrittenAsItsBits_NotZero()
    {
        // WriteParam reads an int32 with long.TryParse: 18446744073709551615 would read as 0, so it goes as -1.
        var game = InvokeGame(Fn("SetMask", Parm("M", "IntProperty", 4, 0)));
        var (_, result) = await Call(game, "write_invoke", new JsonObject
        {
            ["instance_addr"] = "0x1000", ["function"] = "SetMask",
            ["params"] = new JsonObject { ["M"] = JsonNode.Parse("18446744073709551615") },
        });
        Assert.False(result.IsError);
        Assert.StartsWith("FFFFFFFF", game.Sent.Single(r => r["cmd"]!.GetValue<string>() == "invoke_function")
            ["params_hex"]!.GetValue<string>());
    }

    [Theory]
    [InlineData("contains")]
    [InlineData("nearest")]
    public async Task WriteInvoke_OnlyAnExactMatch_IsALiveObject(string kind)
    {
        // A low-confidence match is not GObjects saying "this is an object", whatever address it reports.
        var game = InvokeGame(Fn("Jump"));
        game.Answers["find_by_address"] = r => new JsonObject
        {
            ["found"] = true, ["match_kind"] = kind, ["addr"] = r["addr"]!.GetValue<string>(),
        };
        var (_, result) = await Call(game, "write_invoke",
            new JsonObject { ["instance_addr"] = "0x1000", ["function"] = "Jump" });
        Assert.True(result.IsError);
        Assert.DoesNotContain("invoke_function", game.Commands);
    }

    [Fact]
    public async Task WriteInvoke_TheInstance_MustBeALiveObject()
    {
        var game = InvokeGame(Fn("Jump"));
        OnlyLiveObject(game, "0x2000");
        var (payload, result) = await Call(game, "write_invoke",
            new JsonObject { ["instance_addr"] = "0x1000", ["function"] = "Jump" });
        Assert.True(result.IsError);
        Assert.Contains("not a live object", payload!["error"]!.GetValue<string>());
        Assert.DoesNotContain("invoke_function", game.Commands);
    }

    [Fact]
    public async Task WriteInvoke_AFunctionTakingAnFText_IsRefused_EvenWithItLeftOut()
    {
        // A zeroed FText is not an empty one: the game can crash reading it.
        var game = InvokeGame(Fn("SetText", Parm("InText", "TextProperty", 24, 0)));
        var (payload, result) = await Call(game, "write_invoke",
            new JsonObject { ["instance_addr"] = "0x1000", ["function"] = "SetText" });
        Assert.True(result.IsError);
        Assert.Contains("FText", payload!["error"]!.GetValue<string>());
        Assert.DoesNotContain("invoke_function", game.Commands);
    }

    [Theory]
    [InlineData("ArrayProperty", 16, "[1,2]", "only be passed empty")]
    [InlineData("StrProperty", 16, "\"x\"", "out string")]
    [InlineData("NameProperty", 8, "\"head\"", "FName")]
    [InlineData("IntProperty", 4, "\"abc\"", "integer")]
    [InlineData("IntProperty", 4, "1.5", "integer")]
    [InlineData("BoolProperty", 1, "\"maybe\"", "true or false")]
    [InlineData("FloatProperty", 4, "\"fast\"", "is a float")]
    [InlineData("StructProperty", 16, "{\"A\":1}", "only be passed empty")]   // a struct with no known fields
    public async Task WriteInvoke_RefusesWhatItCannotPassFaithfully(string type, int size, string value, string says)
    {
        var parm = Parm("P", type, size, 0, outp: type == "StrProperty");
        var game = InvokeGame(Fn("F", parm));
        var (payload, result) = await Call(game, "write_invoke", new JsonObject
        {
            ["instance_addr"] = "0x1000", ["function"] = "F",
            ["params"] = new JsonObject { ["P"] = JsonNode.Parse(value) },
        });
        Assert.True(result.IsError);
        Assert.Contains(says, payload!["error"]!.GetValue<string>());
        Assert.DoesNotContain("invoke_function", game.Commands);
    }

    [Fact]
    public async Task WriteInvoke_AnIntegralNumber_IsAnInteger()
    {
        // As the MCP transport gives it: parsed text, "100.0" kept as written (a C# double would serialise as "100").
        var game = InvokeGame(Fn("SetLevel", Parm("L", "IntProperty", 4, 0)));
        var (_, result) = await Call(game, "write_invoke", new JsonObject
        {
            ["instance_addr"] = "0x1000", ["function"] = "SetLevel",
            ["params"] = new JsonObject { ["L"] = JsonNode.Parse("100.0") },
        });
        Assert.False(result.IsError);
        Assert.StartsWith("64000000", game.Sent.Single(r => r["cmd"]!.GetValue<string>() == "invoke_function")
            ["params_hex"]!.GetValue<string>());
    }

    [Fact]
    public async Task WriteInvoke_AStructByItsFields_FromTheDllsLayout()
    {
        var parm = Parm("Pt", "StructProperty", 8, 0);
        parm["struct_type"] = "MyPoint";
        parm["struct_fields"] = new JsonArray(
            new JsonObject { ["name"] = "X", ["type"] = "IntProperty", ["offset"] = 0, ["size"] = 4 },
            new JsonObject { ["name"] = "Y", ["type"] = "IntProperty", ["offset"] = 4, ["size"] = 4 });
        var game = InvokeGame(Fn("SetPoint", parm));
        var (_, result) = await Call(game, "write_invoke", new JsonObject
        {
            ["instance_addr"] = "0x1000", ["function"] = "SetPoint",
            ["params"] = new JsonObject { ["Pt"] = new JsonObject { ["X"] = 3, ["y"] = 4 } },
        });
        Assert.False(result.IsError);
        Assert.Equal("0300000004000000", game.Sent.Single(r => r["cmd"]!.GetValue<string>() == "invoke_function")
            ["params_hex"]!.GetValue<string>()[..16]);

        var (payload, bad) = await Call(game, "write_invoke", new JsonObject
        {
            ["instance_addr"] = "0x1000", ["function"] = "SetPoint",
            ["params"] = new JsonObject { ["Pt"] = new JsonObject { ["Z"] = 1 } },
        });
        Assert.True(bad.IsError);
        Assert.Contains("no field 'Z'", payload!["error"]!.GetValue<string>());
    }

    [Fact]
    public async Task WriteInvoke_AKnownEngineStruct_ByItsTrustedLayout()
    {
        // UE 5 FVector: three doubles, though the DLL walked no fields for it.
        var parm = Parm("NewLocation", "StructProperty", 24, 0);
        parm["struct_type"] = "Vector";
        var game = InvokeGame(Fn("K2_SetActorLocation", parm));
        game.Answers["get_pointers"] = _ => new JsonObject
        {
            ["build_number"] = Constants.McpMinDllBuildForRawWrites, ["ue_version"] = 504,
        };
        var (_, result) = await Call(game, "write_invoke", new JsonObject
        {
            ["instance_addr"] = "0x1000", ["function"] = "K2_SetActorLocation",
            ["params"] = new JsonObject { ["NewLocation"] = new JsonObject { ["X"] = 1, ["Y"] = 2, ["Z"] = 3 } },
        });
        Assert.False(result.IsError);
        string hex = game.Sent.Single(r => r["cmd"]!.GetValue<string>() == "invoke_function")["params_hex"]!
            .GetValue<string>();
        Assert.Equal("000000000000F03F" + "0000000000000040" + "0000000000000840", hex[..48]);   // 1.0, 2.0, 3.0
    }

    [Fact]
    public async Task WriteInvoke_FindsAnInterfacesFunction()
    {
        var game = new FakeGame();
        game.Answers["walk_functions"] = r => r["include_interfaces"]?.GetValue<bool>() == true
            ? new JsonObject { ["functions"] = new JsonArray(
                new JsonObject { ["name"] = "HasTag", ["interface"] = "GameplayTagAssetInterface", ["params"] = new JsonArray() }) }
            : new JsonObject { ["functions"] = new JsonArray() };
        var (_, result) = await Call(game, "write_invoke",
            new JsonObject { ["instance_addr"] = "0x1000", ["function"] = "HasTag" });
        Assert.False(result.IsError);
        Assert.Contains("invoke_function", game.Commands);
    }

    [Fact]
    public async Task WriteInvoke_AFailedCall_SaysSo_WithTheTemplateWarning()
    {
        var game = InvokeGame(Fn("Jump"));
        game.Answers["invoke_function"] = _ => new JsonObject { ["result"] = -4, ["nonstatic_on_template"] = true };
        var (_, result) = await Call(game, "write_invoke",
            new JsonObject { ["instance_addr"] = "0x1000", ["function"] = "Jump" });
        Assert.True(result.IsError);
        Assert.Contains("faulted inside", result.Note);
        Assert.Contains("template", result.Note);
    }

    [Fact]
    public async Task WriteInvoke_WhileItsOwnCallIsStillQueued_IsNeverSentAgain()
    {
        var game = InvokeGame(Fn("Jump"));
        game.Answers["get_holds"] = _ => new JsonObject
        {
            ["holds"] = new JsonArray(),
            ["invokes"] = new JsonArray(new JsonObject
            {
                ["holder"] = new JsonObject { ["kind"] = "client", ["you"] = true }, ["outstanding"] = 1,
            }),
        };
        var (payload, result) = await Call(game, "write_invoke",
            new JsonObject { ["instance_addr"] = "0x1000", ["function"] = "Jump" });
        Assert.True(result.IsError);
        Assert.Contains("do not send it again", payload!["error"]!.GetValue<string>());
        Assert.DoesNotContain("invoke_function", game.Commands);
    }

    [Fact]
    public async Task WriteInvoke_TheUisOutstandingInvoke_IsNamed()
    {
        var game = InvokeGame(Fn("Jump"));
        game.Answers["invoke_function"] = _ => new JsonObject
        {
            ["ok"] = false, ["error"] = "Not invoked: another client's invoke is still queued or running", ["code"] = -20,
            ["hold"] = "invoke_queue",
            ["holder"] = new JsonObject { ["kind"] = "client", ["pid"] = 4321, ["background"] = false, ["you"] = false },
        };
        var (payload, result) = await Call(game, "write_invoke",
            new JsonObject { ["instance_addr"] = "0x1000", ["function"] = "Jump" });
        Assert.True(result.IsError);
        Assert.Contains("the UE5DumpUI window or another program (pid 4321)", payload!["error"]!.GetValue<string>());
    }

    // The dispatcher refuses an if_free change to another's hold with ok:true and code -20, before the invoke handler;
    // write_invoke must name the holder, not read that as a call that failed with a made-up code -999.
    [Fact]
    public async Task WriteInvoke_AHoldAnotherHolds_IsNamed_NotAFailedCall()
    {
        var game = InvokeGame(Fn("ToggleDebugCamera"));
        game.Answers["invoke_function"] = _ => new JsonObject
        {
            ["ok"] = true, ["code"] = -20, ["hold"] = "debug_camera",
            ["holder"] = new JsonObject { ["kind"] = "client", ["pid"] = 4321, ["background"] = false, ["you"] = false },
        };
        var (payload, result) = await Call(game, "write_invoke",
            new JsonObject { ["instance_addr"] = "0x1000", ["function"] = "ToggleDebugCamera" });
        Assert.True(result.IsError);
        string error = payload!["error"]!.GetValue<string>();
        Assert.Contains("the UE5DumpUI window or another program (pid 4321)", error);
        Assert.Contains("debug_camera", error);
        Assert.DoesNotContain("-999", error);
    }

    [Fact]
    public async Task WriteInvoke_Queued_SaysSo_AndNeverShowsTheInputAsOutput()
    {
        var game = InvokeGame(Fn("GetLevel", Parm("ReturnValue", "IntProperty", 4, 0, ret: true)));
        game.Answers["invoke_function"] = _ => new JsonObject { ["result"] = -5, ["result_hex"] = "2A000000" };
        var (payload, result) = await Call(game, "write_invoke",
            new JsonObject { ["instance_addr"] = "0x1000", ["function"] = "GetLevel" });
        Assert.False(result.IsError);
        Assert.True(payload!["queued"]!.GetValue<bool>());
        Assert.Null(payload["return"]);
        Assert.Contains("Do not send it again", result.Note);
    }

    [Fact]
    public async Task WriteInvoke_DecodesTheReturnValue_AndOutParameters()
    {
        var game = InvokeGame(Fn("GetPair", Parm("Count", "IntProperty", 4, 0, outp: true),
            Parm("ReturnValue", "IntProperty", 4, 4, ret: true)));
        game.Answers["invoke_function"] = _ => new JsonObject { ["result"] = 0, ["result_hex"] = "030000002A000000" };
        var (payload, result) = await Call(game, "write_invoke",
            new JsonObject { ["instance_addr"] = "0x1000", ["function"] = "GetPair" });
        Assert.False(result.IsError);
        Assert.Equal("42", payload!["return"]!.GetValue<string>());
        Assert.Equal("3", payload["out"]!["Count"]!.GetValue<string>());
    }

    [Theory]
    [InlineData("IntProperty", 1)]
    [InlineData("SoftObjectProperty", 2)]   // its conversion is a game-thread call of its own
    [InlineData("struct-of-two-weak", 3)]   // and so is each weak or soft field of a struct
    public async Task WriteInvoke_WaitsAsLongAsTheDllMay(string paramType, int calls)
    {
        // A user-set invoke timeout of 60 s: ending first would drop the connection, and every hold with it.
        var parm = paramType == "struct-of-two-weak"
            ? StructParm("P", 16, ("A", "WeakObjectProperty", 0, 8), ("B", "WeakObjectProperty", 8, 8))
            : Parm("P", paramType, 8, 0);
        var game = InvokeGame(Fn("Use", parm));
        game.Answers["get_pointers"] = _ => new JsonObject
        {
            ["build_number"] = Constants.McpMinDllBuildForRawWrites, ["invoke_timeout_ms"] = 60000,
        };
        await Call(game, "write_invoke", new JsonObject { ["instance_addr"] = "0x1000", ["function"] = "Use" });
        int i = game.Sent.FindIndex(r => r["cmd"]!.GetValue<string>() == "invoke_function");
        Assert.True(game.Timeouts[i] >= TimeSpan.FromSeconds(60 * calls), game.Timeouts[i].ToString());
        Assert.True(game.Timeouts[i] < TimeSpan.FromSeconds(60 * (calls + 1)), game.Timeouts[i].ToString());
    }

    [Theory]
    [InlineData(-17, true, "No CheatManager")]
    [InlineData(-6, true, "other way")]
    [InlineData(-1, true, "could not be read")]
    [InlineData(-5, false, "Queued")]
    [InlineData(1, false, null)]
    [InlineData(0, true, "still off")]   // the toggle ran and a fresh read disagrees
    public async Task WriteDebugCamera_ReadsTheGuardedCommandsState(int state, bool error, string? says)
    {
        // It answers in state, not code: reading the code would take every refusal for success.
        var game = new FakeGame();
        game.Answers["set_debug_camera"] = _ => new JsonObject { ["state"] = state };
        var (_, result) = await Call(game, "write_debug_camera", new JsonObject { ["enable"] = true });
        Assert.Equal(error, result.IsError);
        if (says is null) Assert.Null(result.Note);
        else Assert.Contains(says, result.Note!, StringComparison.OrdinalIgnoreCase);
    }

    [Fact]
    public async Task WriteDebugCamera_TheUisOutstandingCall_IsNamed()
    {
        var game = new FakeGame();
        game.Answers["set_debug_camera"] = _ => new JsonObject
        {
            ["state"] = -25, ["code"] = -20, ["hold"] = "invoke_queue",
            ["holder"] = new JsonObject { ["kind"] = "ce", ["you"] = false },
        };
        var (payload, result) = await Call(game, "write_debug_camera", new JsonObject { ["enable"] = true });
        Assert.True(result.IsError);
        Assert.Contains("a Cheat Engine record has a game-thread call still queued", payload!["error"]!.GetValue<string>());
    }

    [Fact]
    public async Task WriteDebugCamera_WithTheHookDown_SaysSo()
    {
        var game = new FakeGame();
        game.Answers["set_debug_camera"] = _ => new JsonObject { ["state"] = -27, ["code"] = -27 };
        var (payload, result) = await Call(game, "write_debug_camera", new JsonObject { ["enable"] = true });
        Assert.True(result.IsError);
        Assert.Contains("hook is not active", payload!["error"]!.GetValue<string>());
    }

    [Fact]
    public async Task WriteDebugCamera_NeedsTheDllThatRecordsAQueuedOnsSender()
    {
        var game = new FakeGame { DllBuild = Constants.McpMinDllBuildForRawWrites - 1 };
        var (_, result) = await Call(game, "write_debug_camera", new JsonObject { ["enable"] = true });
        Assert.True(result.IsError);
        Assert.DoesNotContain("set_debug_camera", game.Commands);
    }

    [Theory]
    [InlineData("write_teleport", """{"x":1,"y":2,"z":3}""", "teleport_recall_marker", 7)]
    [InlineData("write_teleport", """{"x":1,"y":2,"z":3}""", "teleport_get_pose", 1)]
    [InlineData("read_pose", "{}", "teleport_get_pose", 1)]
    [InlineData("write_debug_camera", """{"enable":true}""", "set_debug_camera", 2)]
    [InlineData("write_see_through", """{"enable":true}""", "seethrough_set", 16)]
    [InlineData("write_fly", """{"enable":false}""", "fly_set", 2)]
    [InlineData("write_mouse_cursor", """{"show":true}""", "set_mouse_cursor", 2)]
    public async Task AGameThreadCommand_WaitsAsLongAsTheDllMay_OnEachCall(string tool, string args, string cmd, int calls)
    {
        // A user-set invoke timeout of 60 s on each game-thread call the command makes in turn.
        var game = new FakeGame();
        game.Answers["get_pointers"] = _ => new JsonObject
        {
            ["build_number"] = Constants.McpMinDllBuildForRawWrites, ["invoke_timeout_ms"] = 60000,
        };
        game.Answers["teleport_get_pose"] = _ => new JsonObject { ["x"] = 0.0, ["y"] = 0.0, ["z"] = 0.0 };
        await Call(game, tool, (JsonObject)JsonNode.Parse(args)!);
        int i = game.Sent.FindIndex(r => r["cmd"]!.GetValue<string>() == cmd);
        Assert.True(i >= 0, $"{tool} sent no {cmd}");
        Assert.True(game.Timeouts[i] >= TimeSpan.FromSeconds(60 * calls), $"{tool}: {game.Timeouts[i]}");
    }

    // ── Arguments ───────────────────────────────────────────────────────────────────────────────────────

    [Fact]
    public void Args_ReadLenientlyInTypeAndStrictlyInValue()
    {
        var a = new McpArgs((JsonObject)JsonNode.Parse(
            """{"n":"12","b":"true","s":"x","list":"one","addr":140737488355328,"big":1e20}""")!);
        Assert.Equal(12, a.OptInt("n"));
        Assert.True(a.Bool("b", false));
        Assert.Equal(["one"], a.StrList("list")!);
        Assert.Equal("0x800000000000", a.OptAddr("addr"));
        Assert.Equal(5, a.Int("missing", 5, 1, 10));
        Assert.Equal(10, a.Int("n", 5, 1, 10));
        Assert.Throws<McpToolError>(() => a.OptInt("big"));
        Assert.Throws<McpToolError>(() => a.OptInt("s"));
        Assert.Throws<McpToolError>(() => a.ReqStr("missing"));
    }
}
