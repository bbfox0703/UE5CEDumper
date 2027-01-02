using System.Text.RegularExpressions;
using UE5DumpUI.Models;
using UE5DumpUI.Services;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// [WIKI-TIPS-B3] Teleport / Snapshot / SPC / Class Pivot / Detect Stats text checked against the
/// code, from the Wiki re-translation pass. Where the fact lives in code (record counts, which
/// hotkey section holds a row, the God Mode badge states) the expected text is derived from it.
/// </summary>
public class WikiTooltipAccuracyB3Tests
{
    private const string TeleportVm = "ui/UE5DumpUI/ViewModels/TeleportViewModel.cs";

    [Fact]
    public void Save_CT_tip_states_the_record_counts_the_builders_produce()
    {
        // SaveCtAsync is built from exactly these four builders.
        var tip = EnString("str.Tip.TP.SaveCt");
        Assert.Contains($"{TeleportScriptGenerator.BuildBatchRows().Count} teleport", tip, StringComparison.Ordinal);
        Assert.Contains($"{MovementScriptGenerator.BuildBatchRows(100, 100, 100, 0, 0, -1).Count} movement", tip, StringComparison.Ordinal);
        Assert.Contains($"{TimeDilationScriptGenerator.BuildBatchRows(1.0).Count} time", tip, StringComparison.Ordinal);
        Assert.Contains($"{FlyScriptGenerator.BuildBatchRows().Count} Fly", tip, StringComparison.Ordinal);
    }

    [Fact]
    public async Task Add_actions_tip_states_the_record_counts_the_command_sends()
    {
        // [WIKI-REVIEW-TESTS] AddActionsToCeAsync does not use the .CT builders -- its lists are its
        // own -- so count what the command actually sends, with Experimental on (every group present).
        var dir = Path.Combine(Path.GetTempPath(), $"UE5DumpAddActions_{Guid.NewGuid():N}");
        Directory.CreateDirectory(dir);
        try
        {
            var bridge = new FlyExportFollowsExperimentalTests.RecordingBridge();
            var vm = new UE5DumpUI.ViewModels.TeleportViewModel(new StubDumpService(), new MockLoggingService(),
                new FlyExportFollowsExperimentalTests.SavingPlatform(dir), aobMaker: bridge,
                experimentalGate: new FlyExportFollowsExperimentalTests.Gate(true));
            await vm.AddActionsToCeCommand.ExecuteAsync(null);

            int Sent(string prefix) => bridge.Descriptions.Count(d => d.StartsWith(prefix, StringComparison.Ordinal));
            var tip = EnString("str.Tip.TP.AddActions");
            Assert.Contains($"{Sent("Teleport:")} teleport", tip, StringComparison.Ordinal);
            Assert.Contains($"{Sent("Movement:")} movement", tip, StringComparison.Ordinal);
            Assert.Contains($"{Sent("Time:")} time", tip, StringComparison.Ordinal);
            Assert.Contains($"{Sent("Fly:")} Fly", tip, StringComparison.Ordinal);
        }
        finally { try { Directory.Delete(dir, recursive: true); } catch { /* best-effort */ } }
    }

    [Fact]
    public void Gravity_direction_is_UE5_3_everywhere_as_the_DLL_says()
    {
        // Laufen.h: UE5.3+ (stock 5.3 honours GravityDirection, [R7-X7]).
        Assert.Contains("UE5.3+", File.ReadAllText(Repo("dll/src/Laufen.h")), StringComparison.Ordinal);
        // Comments too: "pre-5.4" beside a UE5.3+ edit slipped past a plain "UE5.4+" check
        // [WIKI-REVIEW-TEXT]. Test files may still quote the old message as history.
        var stale = new Regex(@"pre-5\.4|5\.4\+", RegexOptions.IgnoreCase);
        foreach (var rel in new[] { "ui/UE5DumpUI/Resources/Strings/en.axaml", TeleportVm,
                                    "ui/UE5DumpUI/Services/MovementScriptGenerator.cs",
                                    "ui/UE5DumpUI/Models/TeleportModels.cs",
                                    "ui/UE5DumpUI/Core/IDumpService.cs" })
        {
            var hit = stale.Match(File.ReadAllText(Repo(rel)));
            Assert.False(hit.Success, $"{rel} still says \"{hit.Value}\"");
        }
        Assert.Contains("UE5.3+", EnString("str.Tip.TP.GdRefresh"), StringComparison.Ordinal);
        Assert.DoesNotContain("not yet exposed", EnString("str.TP.GrHint"), StringComparison.Ordinal);
    }

    [Fact]
    public void Hotkey_hints_name_the_section_that_holds_the_row()
    {
        var vm = File.ReadAllText(Repo(TeleportVm));
        var sectionOf = Regex.Matches(vm,
                @"\b(Experimental)?HotkeyRows\.Add\(new TeleportHotkeyRow \{ ActionId = ""[^""]+"",\s*DisplayName = ""([^""]+)""")
            .ToDictionary(m => m.Groups[2].Value,
                          m => EnString(m.Groups[1].Success ? "str.TP.ExpHkHeader" : "str.TP.HkHeader"));
        foreach (var (hint, row) in new[] { ("str.TP.SjHotkeyHint", "Super Jump toggle"),
                                            ("str.TP.FlyHotkeyHint", "Fly toggle"),
                                            ("str.TP.SeeThroughHotkeyHint", "See-through toggle"),
                                            ("str.TP.GdHotkeyHint", "Gravity Dir toggle") })
        {
            var text = EnString(hint);
            Assert.Contains($"\"{row}\"", text, StringComparison.Ordinal);
            Assert.Contains(sectionOf[row], text, StringComparison.Ordinal);
        }

        var expHint = EnString("str.TP.ExpHkHint");
        foreach (Match m in Regex.Matches(vm, @"\bExperimentalHotkeyRows\.Add\(new TeleportHotkeyRow \{ ActionId = ""[^""]+"",\s*DisplayName = ""([^""]+)"""))
            Assert.Contains(m.Groups[1].Value, expHint, StringComparison.Ordinal);
    }

    [Fact]
    public void Cursor_hotkey_tip_spells_out_each_rung_of_the_ladder()
    {
        // [TP-CURSORHK-TIP] "Ctrl+F8→F5" read as a key sequence. Each modifier's first and last
        // candidate must appear as a full combo, taken from the service's own ladder.
        var svc = File.ReadAllText(Repo("ui/UE5DumpUI/Services/WindowsGlobalHotkeyService.cs"));
        var ladder = Regex.Matches(svc, @"\(HotkeyModifiers\.(\w+),\s*VK_F\d+,\s*""([^""]+)""\)")
            .Select(m => (Mod: m.Groups[1].Value, Label: m.Groups[2].Value)).ToList();
        Assert.True(ladder.Count >= 4, "the cursor-hotkey ladder was not found");
        var tip = EnString("str.Tip.TP.CursorHotkey");
        foreach (var rung in ladder.GroupBy(r => r.Mod))
        {
            Assert.Contains(rung.First().Label, tip, StringComparison.Ordinal);
            Assert.Contains(rung.Last().Label, tip, StringComparison.Ordinal);
        }
    }

    [Fact]
    public void Run_BugItGo_hint_says_it_runs_the_field()
    {
        var vm = File.ReadAllText(Repo(TeleportVm));
        var hint = Regex.Match(vm, @"DisplayName = ""Run BugItGo"",\s*Hint = ""([^""]+)""");
        Assert.True(hint.Success);
        Assert.DoesNotContain("last BugIt", hint.Groups[1].Value, StringComparison.Ordinal);
        Assert.Contains("BugItGo field", hint.Groups[1].Value, StringComparison.Ordinal);
    }

    [Fact]
    public void God_Mode_refresh_tip_names_every_badge_state()
    {
        var vm = File.ReadAllText(Repo(TeleportVm));
        int at = vm.IndexOf("private void ApplyProtectState(", StringComparison.Ordinal);
        var body = vm[at..vm.IndexOf("};", at, StringComparison.Ordinal)];
        var states = Regex.Matches(body, @"=> \(""([^""]+)"",").Select(m => m.Groups[1].Value).ToList();
        Assert.True(states.Count >= 5, "badge states not found");
        var tip = EnString("str.Tip.TP.GmRefresh");
        foreach (var s in states)
            Assert.Contains(s, tip, StringComparison.Ordinal);
    }

    [Fact]
    public void No_UI_string_cites_a_repo_document_or_carries_CJK_text()
    {
        var cjk = new Regex(@"[぀-ヿ㐀-䶿一-鿿]");
        foreach (var (key, value) in AllStrings())
        {
            Assert.False(Regex.IsMatch(value, @"docs/|\.md\b"), $"{key} cites a repo document: {value}");
            Assert.False(cjk.IsMatch(value), $"{key} carries CJK text in an English string: {value}");
        }
    }

    [Fact]
    public void Snapshot_SPC_Pivot_Detect_texts_match_the_code()
    {
        // DenylistScope keeps Diff / Spc / Pivot apart; the hint is shown on two of them.
        Assert.DoesNotContain("also filters", EnString("str.Noise.PanelHint"), StringComparison.Ordinal);
        // SnapshotStore.DiscoverChangesAsync is a local SQLite query, not the DLL.
        Assert.DoesNotContain("server-side", EnString("str.Pivot.Discover.Limits"), StringComparison.Ordinal);
        // DetectStatsViewModel filters with ObjectTreeFilter.MatchesAllTerms.
        var detect = EnString("str.Tip.Detect.Filter");
        Assert.DoesNotContain("substring", detect, StringComparison.OrdinalIgnoreCase);
        Assert.Contains("ANDed", detect, StringComparison.Ordinal);
    }

    private static string Repo(string rel) => NumericInputCoercionTests.RepoFile(rel);

    /// <summary>[UI-TEXT-AUDIT-2026-11-18] UT-41: Collapse Pointer Nodes collapses every group below the root, a map's
    /// element folders as well as pointers, structs and array elements; the tip says every group rather than listing some.</summary>
    [Fact]
    public void Collapse_pointer_nodes_tip_says_every_group_below_the_root_collapses()
    {
        var xml = CeXmlExportService.GenerateInstanceXml("\"Game.exe\"+1000", "MyObj", "UMyClass", new[]
        {
            new UE5DumpUI.Models.LiveFieldValue
            {
                Name = "ScoreMap", TypeName = "MapProperty", Offset = 0x100, Size = 0x50,
                MapCount = 2, MapKeyType = "IntProperty", MapValueType = "FloatProperty", MapKeySize = 4, MapValueSize = 4,
                MapElements = new List<UE5DumpUI.Models.ContainerElementValue>
                {
                    new() { Index = 0, Key = "42", Value = "3.14", KeyHex = "2A000000", ValueHex = "C3F54840" },
                    new() { Index = 3, Key = "99", Value = "2.71", KeyHex = "63000000", ValueHex = "AE472D40" },
                },
            },
        }, collapsePointerNodes: true);
        foreach (var element in new[] { "\"[0] 42\"", "\"[3] 99\"" })
        {
            int at = xml.IndexOf(element, StringComparison.Ordinal);
            Assert.True(at >= 0, $"{element} was not emitted");
            var header = xml[at..xml.IndexOf("<CheatEntries>", at, StringComparison.Ordinal)];
            Assert.Contains("<Options moHideChildren=\"1\" moDeactivateChildrenAsWell=\"1\"/>", header, StringComparison.Ordinal);
        }

        var tip = EnString("str.Tip.CollapsePointers");
        Assert.Contains("every group below the root", tip, StringComparison.Ordinal);
        Assert.DoesNotContain("array-element", tip, StringComparison.Ordinal);
    }

    // [UI-TEXT-AUDIT-2026-11-18] UT-18. Collapse Pointer Nodes reaches Copy CE Field as well as Copy CE XML; the tip names
    // both by their buttons.
    [Fact]
    public void Collapse_pointer_nodes_tip_names_both_CE_XML_copies()
    {
        var lw = File.ReadAllText(Repo("ui/UE5DumpUI/ViewModels/LiveWalkerViewModel.cs")).Replace("\r\n", "\n");
        foreach (var method in new[] { "ExportCeXmlAsync", "ExportCeFieldXmlAsync" })
        {
            int at = lw.IndexOf($" Task {method}(", StringComparison.Ordinal);
            Assert.True(at >= 0, $"{method} was not found");
            var body = lw[at..lw.IndexOf("\n    }\n", at, StringComparison.Ordinal)];
            Assert.Contains("collapsePointerNodes: CollapsePointerNodes", body, StringComparison.Ordinal);
        }

        var copyCeField = new UE5DumpUI.ViewModels.LiveWalkerViewModel(new StubDumpService(), new MockLoggingService(),
            new MockPlatformService(Path.GetTempPath())).ExportCeFieldButtonLabel;
        var tip = EnString("str.Tip.CollapsePointers");
        Assert.Contains(EnString("str.LiveWalker.ExportCE"), tip, StringComparison.Ordinal);
        Assert.Contains(copyCeField, tip, StringComparison.Ordinal);
    }

    // [UI-TEXT-AUDIT-2026-11-18] UT-17. The Functions filter matches the interface a function comes through as well as
    // its name (FilterBoxViewKeepTests pins the matcher); the tip says so, in the words the Name column shows it with.
    [Fact]
    public void Function_filter_tip_says_it_matches_the_interface_too()
    {
        var via = EnString("str.LiveWalker.ViaInterface");   // "{0}  (via {1})"
        var shown = via[via.IndexOf('(')..via.IndexOf("{1}", StringComparison.Ordinal)].TrimEnd();
        var tip = EnString("str.Tip.LiveWalker.FuncFilter");
        Assert.Contains(shown, tip, StringComparison.Ordinal);
        Assert.Contains("interface", tip, StringComparison.OrdinalIgnoreCase);
        Assert.Contains("ANDed", tip, StringComparison.Ordinal);
    }

    // [UI-TEXT-AUDIT-2026-11-18] UT-16. The Options tip names every setting its flyout holds and says they are kept;
    // each control the flyout binds is in the window's persisted sets.
    [Fact]
    public void Options_tip_names_every_setting_in_the_flyout_and_says_they_are_kept()
    {
        var doc = System.Xml.Linq.XDocument.Load(Repo("ui/UE5DumpUI/Views/MainWindow.axaml"));
        var flyout = doc.Descendants().Single(e => e.Name.LocalName == "DropDownButton"
            && (string?)e.Attribute("Content") == "{StaticResource str.Toolbar.Options}");
        var tip = EnString("str.Tip.Toolbar.Options");
        Assert.DoesNotContain("per session", tip, StringComparison.OrdinalIgnoreCase);
        Assert.Contains("kept across restarts", tip, StringComparison.Ordinal);

        // A label is a toolbar string on a control that is always shown; a conditional warning is not a setting.
        var labels = flyout.Descendants()
            .Where(e => e.Attribute("IsVisible") is null)
            .Select(e => Regex.Match((string?)e.Attribute("Text") ?? (string?)e.Attribute("Content") ?? "",
                                     @"^\{StaticResource (str\.Toolbar\.[\w.]+)\}$"))
            .Where(m => m.Success)
            .Select(m => EnString(m.Groups[1].Value).TrimEnd(':'))
            .ToList();
        Assert.True(labels.Count >= 8, $"only {labels.Count} labels found in the Options flyout");
        foreach (var label in labels)
            Assert.Contains(label, tip, StringComparison.Ordinal);

        var vm = File.ReadAllText(Repo("ui/UE5DumpUI/ViewModels/MainWindowViewModel.cs"));
        string Set(string name)
        {
            int at = vm.IndexOf($"HashSet<string> {name} = new()", StringComparison.Ordinal);
            Assert.True(at >= 0, $"{name} was not found");
            return vm[at..vm.IndexOf("};", at, StringComparison.Ordinal)];
        }
        var main = Set("MainPersist");
        var liveWalker = Set("LiveWalkerPersist");
        foreach (var control in flyout.Descendants().Where(e => e.Name.LocalName is "Slider" or "CheckBox"))
        {
            var b = Regex.Match((string?)control.Attribute("Value") ?? (string?)control.Attribute("IsChecked") ?? "",
                                @"^\{Binding (LiveWalker\.)?(\w+)\}$");
            Assert.True(b.Success, $"unexpected binding on a {control.Name.LocalName} in the Options flyout");
            Assert.Contains(b.Groups[1].Success ? $"nameof(LiveWalkerViewModel.{b.Groups[2].Value})" : $"nameof({b.Groups[2].Value})",
                            b.Groups[1].Success ? liveWalker : main, StringComparison.Ordinal);
        }
    }

    // [UI-TEXT-AUDIT-2026-11-18] UT-14. String Len reaches every Live Walker output that writes a string record or a
    // CSX string child, not only the two CE XML copies; the tip names each by its button.
    [Fact]
    public void String_Len_tip_names_every_output_that_uses_it()
    {
        var lw = File.ReadAllText(Repo("ui/UE5DumpUI/ViewModels/LiveWalkerViewModel.cs")).Replace("\r\n", "\n");
        foreach (var method in new[] { "ExportCeXmlAsync", "ExportCeFieldXmlAsync", "ExportCsxCoreAsync",
                                       "PushCsxToCeAsync", "PushCeFieldToCeAsync", "AddRecordToCeAsync" })
        {
            int at = lw.IndexOf($" Task {method}(", StringComparison.Ordinal);
            Assert.True(at >= 0, $"{method} was not found");
            var body = lw[at..lw.IndexOf("\n    }\n", at, StringComparison.Ordinal)];
            Assert.Contains("CeStringLength", body, StringComparison.Ordinal);
        }

        var copyCeField = new UE5DumpUI.ViewModels.LiveWalkerViewModel(new StubDumpService(), new MockLoggingService(),
            new MockPlatformService(Path.GetTempPath())).ExportCeFieldButtonLabel;
        var tip = EnString("str.Tip.StringLength");
        foreach (var label in new[] { EnString("str.LiveWalker.ExportCE"), copyCeField, EnString("str.LiveWalker.ExportCsx"),
                                      EnString("str.LiveWalker.PushCsxToCe"), EnString("str.LiveWalker.AddToCe"),
                                      EnString("str.LiveWalker.PushCeField") })
            Assert.Contains(label, tip, StringComparison.Ordinal);
    }

    [Fact]
    public void Main_hotkey_hint_names_Gravity_Dir_and_Get_POV()
    {
        // [UI-TEXT-AUDIT-2026-11-18] UT-08: both rows are in the main hotkey list that str.TP.HkHint introduces.
        var vm = File.ReadAllText(Repo(TeleportVm));
        var hint = EnString("str.TP.HkHint");
        foreach (var (row, words) in new[] { ("Gravity Dir toggle", "Gravity Dir"), ("Get POV", "Get POV") })
        {
            Assert.Matches(@"(?<!Experimental)HotkeyRows\.Add\(new TeleportHotkeyRow \{ ActionId = ""[^""]+"",\s*DisplayName = """
                           + Regex.Escape(row) + @"""", vm);
            Assert.Contains(words, hint, StringComparison.Ordinal);
        }
    }

    // ── [UI-TEXT-3863-2027-01-02] ─────────────────────────────────────────────────────────────────────────────

    [Fact]
    public void Drill_depth_tip_reaches_as_far_as_its_slider()
    {
        var slider = Regex.Match(File.ReadAllText(Repo("ui/UE5DumpUI/Views/MainWindow.axaml")),
            @"<Slider Value=""\{Binding CsxDrilldownDepth\}""\s+Minimum=""0"" Maximum=""(\d+)""");
        Assert.True(slider.Success, "the drill depth slider was not found");
        Assert.Contains($"5-{slider.Groups[1].Value} deep", EnString("str.Tip.CsxDepth"), StringComparison.Ordinal);
    }

    [Fact]
    public void Every_export_option_has_the_tooltip_the_menu_button_sends_the_user_to()
    {
        var panel = File.ReadAllText(Repo("ui/UE5DumpUI/Views/LiveWalkerPanel.axaml"));
        int from = panel.IndexOf("{StaticResource str.Tip.LiveWalker.ExportOptions}", StringComparison.Ordinal);
        Assert.True(from > 0);
        var menu = panel[from..panel.IndexOf("</MenuFlyout>", from, StringComparison.Ordinal)];
        var items = Regex.Matches(menu, @"<MenuItem .*?/>", RegexOptions.Singleline);
        Assert.NotEmpty(items);
        Assert.All(items, i => Assert.Contains("ToolTip.Tip=", i.Value, StringComparison.Ordinal));
        Assert.Contains("own tooltip", EnString("str.Tip.LiveWalker.ExportOptions"), StringComparison.Ordinal);
    }

    [Theory]
    // what each says, in the words that carry the fact
    [InlineData("str.Tip.IF.Props", "not decoded to its end")]
    [InlineData("str.Tip.IF.Props", "cannot be looked into")]
    [InlineData("str.Tip.IF.BatchProps", "not decoded to its end")]
    [InlineData("str.Tip.IF.BatchProps", "stops at the same place")]
    [InlineData("str.Tip.Pointers.ResetAllCache", "version override and invoke timeout")]
    [InlineData("str.Pointers.RegisterGObjectsSymbolTip", "Nothing is pushed")]
    [InlineData("str.Pointers.RegisterGObjectsSymbolTip", "warns about it")]
    [InlineData("str.Pointers.RegisterGNamesSymbolTip", "Nothing is pushed")]
    [InlineData("str.Pointers.RegisterGNamesSymbolTip", "warns about it")]
    [InlineData("str.Tip.TP.AddActions", "reminder record")]
    [InlineData("str.Tip.TP.AddActions", "not to click again after a timeout")]
    [InlineData("str.Tip.TP.LibExportLua", "reminder record")]
    [InlineData("str.Tip.TP.LibExportLua", "not to click again after a timeout")]
    [InlineData("str.Tip.LiveWalker.ExportOptions", "guessed fields")]
    [InlineData("str.LiveWalker.AddressHint", "Game.exe+offset")]
    [InlineData("str.InstanceFinder.AddressHint", "Game.exe+offset")]
    [InlineData("str.InstanceFinder.ContainerMatches", "the buffer of")]
    [InlineData("str.Snapshot.ArraysCapped", "elements past its first {1:N0} places")]
    [InlineData("str.Tip.ProxyDeploy.ColSuggested", "same name")]
    [InlineData("str.Tip.ProxyDeploy.SuggestToggle", "same name")]
    [InlineData("str.InstanceFinder.ContainerMatches", "array, map or set")]
    public void A_text_says_what_the_program_does(string key, string words)
        => Assert.Contains(words, EnString(key), StringComparison.Ordinal);

    [Fact]
    public void Value_Search_Cancel_tip_says_a_Next_Scan_is_finished()
    {
        var tip = EnString("str.Tip.VS.Cancel");
        Assert.Contains($"A {EnString("str.VS.NextScan")} cannot be stopped", tip, StringComparison.Ordinal);
        Assert.Contains(EnString("str.VS.FirstScan"), tip, StringComparison.Ordinal);
    }

    [Fact]
    public void Auto_snapshot_retention_tip_says_when_FixedCount_stops()
    {
        var tip = EnString("str.Tip.Snapshot.Auto.Retention");
        Assert.Contains($"{AutoSnapshotPlanner.MaxUnusableInARow} unusable captures in a row", tip, StringComparison.Ordinal);
        Assert.DoesNotContain("exactly N times", tip, StringComparison.Ordinal);
    }

    // ── [UI-TEXT-3865-2027-01-02] ─────────────────────────────────────────────────────────────────────────────

    [Theory]
    [InlineData("str.Tip.TP.FlyPreset", "Turn with the mouse or gamepad")]
    [InlineData("str.TP.FlyHint", "stay level")]
    [InlineData("str.Tip.TP.RelHoriz", "the actor's own forward vector")]
    [InlineData("str.TP.SeeThroughHint", "within 5 minutes")]
    [InlineData("str.TP.SeeThroughHint", "as many objects as Pierce depth says")]
    [InlineData("str.TP.GmHint", "send it to Cheat Engine with +CE")]
    [InlineData("str.Tip.TP.MsLocate", "send it to Cheat Engine")]
    [InlineData("str.Tip.TP.LocateSpeed", "send them to Cheat Engine")]
    [InlineData("str.TP.CursorForceHint", "earlier input mode is not restored")]
    [InlineData("str.Tip.TP.CursorOn", "game-and-UI input mode")]
    [InlineData("str.Tip.TP.CursorOff", "game-only input mode")]
    [InlineData("str.Tip.TP.TrainerExport", "not the sliders'")]
    [InlineData("str.Tip.InstanceFinder.LocateGWorld", "open the instance in Live Walker")]
    [InlineData("str.Tip.InstanceFinder.LocateGameEngine", "open the instance in Live Walker")]
    [InlineData("str.Tip.LiveWalker.ExcludeSysComponents", "Array elements are not filtered")]
    [InlineData("str.Tip.LiveWalker.ExcludeSysComponents", "keeps only its Key")]
    [InlineData("str.Tip.LiveWalker.CeAA", "otherwise it is copied to the clipboard")]
    [InlineData("str.Tip.InstanceFinder.ExportCE", "its current address")]
    [InlineData("str.Tip.FindEntries", "Every search starts from the Find entry")]
    [InlineData("str.Tip.PropertySearch.MaxResults", "The search stops when it reaches this many rows")]
    [InlineData("str.Tip.VS.MaxResults", "their first 256 elements")]
    [InlineData("str.Tip.VS.DataType", "the first 256 elements")]
    [InlineData("str.Tip.Snapshot.NativeC", "the row still joins")]
    [InlineData("str.Tip.Group.MatchedOffline", "may be unrelated to each other")]
    [InlineData("str.Snapshot.Auto.Hint", "Switch it off to stop it")]
    [InlineData("str.Tip.PropertySearch.GameOnly", "Applies to the next Search")]
    [InlineData("str.Tip.GameClassFilter.GameOnly", "Applies to the next Load")]
    [InlineData("str.Tip.Con.GameOnly", "press Load again")]
    [InlineData("str.Tip.ClassFilter.AutoDetect", "CharacterMovementComponent")]
    [InlineData("str.Spc.Group.Intro", "Tick the snapshots below")]
    [InlineData("str.Tip.Con.DbgCam.State", "OriginalControllerRef")]
    [InlineData("str.Tip.PropertySearch.ForcedCapped", "often, but not always")]
    [InlineData("str.LF.PerFrame.BaselineMismatch", "cannot be compared")]
    [InlineData("str.Tip.LF.Settings.Toggle", "are not kept")]
    [InlineData("str.Tip.IP.GenerateCT", "only a placeholder")]
    [InlineData("str.Tip.IF.CopyAaScript", "with neither")]
    [InlineData("str.Tip.Con.CopyAaScript", "with neither")]
    [InlineData("str.Tip.Script.OpenCall", "there it follows the jump")]
    [InlineData("str.LF.Trace.Confirm.Message", "except the per-frame functions")]
    [InlineData("str.Tip.LF.Trace.Memory", "plus the snapshot buffer")]
    [InlineData("str.Tip.CT.ExportParamsCsv", "its raw bytes as hex")]
    [InlineData("str.Pointers.VersionTooOld", "then restart the game")]
    [InlineData("str.Pointers.EnginePreUE4", "then restart the game")]
    [InlineData("str.Pointers.TestScan.Result", "the pointers were not checked")]
    [InlineData("str.System.Diag.RefreshTip", "dispatch table below")]
    public void A_text_says_what_the_program_does_3865(string key, string words)
        => Assert.Contains(words, EnString(key), StringComparison.Ordinal);

    [Theory]
    [InlineData("str.Tip.TP.FlyPreset", "Q/E")]
    [InlineData("str.Tip.TP.FlyPreset", "Ins/Del")]
    [InlineData("str.TP.FlyHint", "fly where the camera looks")]
    [InlineData("str.TP.SeeThroughHint", "one nearest occluder")]
    [InlineData("str.TP.GmHint", "freeze the health value in Value Search")]
    [InlineData("str.Tip.TP.LibExportLuaNoDll", "button on its left")]
    [InlineData("str.Tip.InstanceFinder.LocateGWorld", "stops at the parent")]
    [InlineData("str.Tip.InstanceFinder.LocateGameEngine", "stops at the parent")]
    [InlineData("str.Tip.InstanceFinder.ExportCE", "CE XML pointer chain")]
    [InlineData("str.Tip.FindEntries", "for the next one")]
    [InlineData("str.Tip.PropertySearch.MaxResults", "always exhaustive")]
    [InlineData("str.Tip.VS.MaxResults", "there is no per-array cap")]
    [InlineData("str.Tip.VS.DataType", "FTransform")]
    [InlineData("str.Tip.Snapshot.NativeC", "simply won't join")]
    [InlineData("str.Tip.Group.MatchedOffline", "preferring")]
    [InlineData("str.Tip.ClassFilter.AutoDetect", "never your gameplay classes")]
    [InlineData("str.LF.PerFrame.BaselineMismatch", "read as NEW")]
    [InlineData("str.Pointers.TestScan.Result", "already found")]
    public void A_text_no_longer_says_what_is_not_so(string key, string words)
        => Assert.DoesNotContain(words, EnString(key), StringComparison.Ordinal);

    [Fact]
    public void Fly_preset_tip_names_the_keys_the_presets_name()
    {
        var presets = Regex.Match(File.ReadAllText(Repo(TeleportVm)), @"FlyPresets \{ get; \} = new\[\]\s*\{(.*?)\};", RegexOptions.Singleline);
        Assert.True(presets.Success, "FlyPresets was not found");
        var tip = EnString("str.Tip.TP.FlyPreset");
        foreach (var keys in new[] { "8/4/2/6 move", "Z/C up-down", "1/3 up-down", "PgUp/PgDn up-down" })
        {
            Assert.Contains(keys, presets.Groups[1].Value, StringComparison.Ordinal);
            Assert.Contains(keys, tip, StringComparison.Ordinal);
        }
    }

    // Each names a button or a command by its own label.
    [Fact]
    public void A_text_that_names_a_button_uses_its_label()
    {
        Assert.Contains($"\"{EnString("str.TP.LibImportApply")}\"", EnString("str.Tip.TP.LibImportCsv"), StringComparison.Ordinal);
        Assert.Contains(EnString("str.Tools.InjectFreezeHelperLua"), EnString("str.Tip.IP.GenerateCT"), StringComparison.Ordinal);
        Assert.Contains($"\"{EnString("str.TP.LibExportLua")}\"", EnString("str.Tip.TP.LibExportLuaNoDll"), StringComparison.Ordinal);
        foreach (var k in new[] { "str.Spc.CopyAddr", "str.Spc.OpenWalker" })
            Assert.Contains(EnString(k), EnString("str.Spc.BaselineHint"), StringComparison.Ordinal);
    }

    [Fact]
    public void Periodic_tip_gives_the_limits_the_Timer_tag_has()
    {
        static PeProfileEntry At(double ms, long gaps) => new() { MeanPeriodMs = ms, GapSamples = gaps, Cv = 0.0 };
        Assert.True(At(30_000, 3).IsPeriodic);
        Assert.False(At(30_001, 3).IsPeriodic);
        Assert.False(At(1_000, 2).IsPeriodic);   // three calls
        var tip = EnString("str.Tip.LF.PeriodicOnly");
        Assert.Contains("only after 4 calls", tip, StringComparison.Ordinal);
        Assert.Contains("slower than 30 s is never tagged", tip, StringComparison.Ordinal);
    }

    [Fact]
    public void Connect_line_of_Snapshot_is_bound_to_the_connection()
    {
        var panel = File.ReadAllText(Repo("ui/UE5DumpUI/Views/SnapshotPanel.axaml"));
        int at = panel.IndexOf("{StaticResource str.Snapshot.NotConnected}", StringComparison.Ordinal);
        Assert.True(at > 0);
        Assert.Contains("{Binding IsNotConnected}", panel[at..panel.IndexOf("/>", at, StringComparison.Ordinal)], StringComparison.Ordinal);
    }

    [Fact]
    public void No_text_has_a_capital_after_a_semicolon_unless_the_word_is_a_name()
        => Assert.DoesNotContain(AllStrings(), s => Regex.IsMatch(s.Value, @"; (Nothing|The|A|It|This|Running|When|Only) "));

    private static IEnumerable<(string Key, string Value)> AllStrings()
    {
        var axaml = File.ReadAllText(Repo("ui/UE5DumpUI/Resources/Strings/en.axaml"));
        foreach (Match m in Regex.Matches(axaml, @"x:Key=""(str\.[^""]+)"">(.*?)</sys:String>", RegexOptions.Singleline))
            yield return (m.Groups[1].Value, System.Net.WebUtility.HtmlDecode(m.Groups[2].Value));
    }

    private static string EnString(string key)
    {
        foreach (var (k, v) in AllStrings())
            if (k == key) return v;
        Assert.Fail($"{key} missing from en.axaml");
        return "";
    }
}
