using System.Linq;
using UE5DumpUI.Models;
using UE5DumpUI.Services;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// Locks the Fly (Dunste) DLL-mailbox AA Script shape: STATEFUL toggles driving
/// CMD_FLY(11) — FLY_OP_SET_ENABLED(0) for Fly, FLY_OP_SET_NOCLIP(4) for Noclip.
/// The op rides in instanceAddr (0x10), the on/off value in ufuncAddr (0x18), and
/// the command is written LAST to 0x00. Self-contained (no helper-file dependency).
/// </summary>
public class FlyScriptGeneratorTests
{
    // [FLY-PRESET-OFF-2026-12-29] The DLL has one flight. The preset ticked last flies; the row it took over from ends nothing.
    [Theory]
    [InlineData("untick(1) untick(2)", "on on - off")]
    [InlineData("untick(2) untick(1)", "on on off -")]
    [InlineData("pawn = false tick(3) untick(1) untick(2)", "on on refused - off")]
    [InlineData("rows[2] = nil untick(1)", "on on off")]                                      // the row that flies was deleted
    [InlineData("rows[2] = { Active = true, Script = 'mine' } untick(1)", "on on off")]       // ...and its ID is another record's
    [InlineData("rows[2] = nil untick(1) tick(1) untick(1)", "on on off on off")]
    public void Unticking_a_preset_ends_the_flight_only_when_it_is_that_presets(string after, string expected)
    {
        var lua = new System.Text.StringBuilder("local SRC = {}\n");
        for (int p = 0; p < 3; p++)
        {
            string s = FlyScriptGenerator.Generate(FlyScriptGenerator.FlyToggle.Enabled, p);
            string Block(string head) => System.Text.RegularExpressions.Regex.Match(s, head + @"\]\s*\{\$lua\}\n(.*?)\n\{\$asm\}",
                System.Text.RegularExpressions.RegexOptions.Singleline).Groups[1].Value;
            lua.Append($"SRC[{p + 1}] = {{ on = [==[{Block(@"\[ENABLE")}]==], off = [==[{Block(@"\[DISABLE")}]==] }}\n");
        }
        lua.Append($$"""
            local MB, CV, said, pawn, op, val, state = 0x10000, 0x20000, {}, true, 0, 0, 0
            function getAddressSafe(n) return n:find('Contract') and CV or MB end
            function readInteger(a)
              if a == CV then return 1127564629 elseif a == CV + 4 then return 999 elseif a == CV + 8 then return 1 end
              if a == MB + {{CeMailboxLayout.OffStatus}} then return 1 end
              if a == MB + {{CeMailboxLayout.OffResult}} then return state end
              return 0
            end
            function writeQword(a, v)
              if a == MB + {{CeMailboxLayout.OffInstanceAddr}} then op = v elseif a == MB + {{CeMailboxLayout.OffUfuncAddr}} then val = v end
            end
            function writeInteger(a, v)
              if a ~= MB + {{CeMailboxLayout.OffCmd}} then return end
              state = val
              if op == {{(int)FlyScriptGenerator.FlyToggle.Enabled}} then
                if val == 1 and not pawn then state = -3 end
                said[#said + 1] = state < 0 and 'refused' or val == 1 and 'on' or 'off'
              end
            end
            function getTickCount() return 0 end
            function sleep() end
            function processMessages() end
            function processMessagesPaintOnly() end
            function synchronize(f) f() end
            function showMessage() end
            function getLuaEngine() return { Close = function() end } end
            function createTimer() return { destroy = function() end } end
            local rows = {}
            function getAddressList() return { getMemoryRecordByID = function(id) return rows[id] end } end
            local function run(i, part)
              rows[i] = rows[i] or { ID = i, Script = SRC[i].on }
              local n = #said
              assert(load('local syntaxcheck,memrec=...\n' .. SRC[i][part]))(false, rows[i])
              if #said == n then said[n + 1] = '-' end
            end
            local function tick(i) run(i, 'on') rows[i].Active = said[#said] == 'on' end
            local function untick(i) run(i, 'off') rows[i].Active = false end
            tick(1) tick(2) {{after}}
            io.write(table.concat(said, ' '))
            """);
        var (exit, o) = CeLua53Host.Run(lua.ToString());
        Assert.True(exit == 0, o);
        Assert.Equal(expected, o.Trim());
    }

    [Fact]
    public void Generate_emits_enable_and_disable_blocks()
    {
        var s = FlyScriptGenerator.Generate(FlyScriptGenerator.FlyToggle.Enabled);
        Assert.Contains("[ENABLE]", s);
        Assert.Contains("[DISABLE]", s);
    }

    [Fact]
    public void Generate_enables_on_tick_and_disables_on_untick()
    {
        var s = FlyScriptGenerator.Generate(FlyScriptGenerator.FlyToggle.Enabled);
        Assert.Contains("writeQword(mb + 0x18, 1)", s);   // [ENABLE] value = ON
        Assert.Contains("writeQword(mb + 0x18, 0)", s);   // [DISABLE] value = OFF
    }

    [Fact]
    public void Fly_selects_set_enabled_op_zero()
    {
        var s = FlyScriptGenerator.Generate(FlyScriptGenerator.FlyToggle.Enabled);
        var ops = s.Split("writeQword(mb + 0x10, 0)").Length - 1;
        Assert.Equal(2, ops);   // FLY_OP_SET_ENABLED=0, one per block
    }

    [Fact]
    public void Noclip_selects_set_noclip_op_four()
    {
        var s = FlyScriptGenerator.Generate(FlyScriptGenerator.FlyToggle.Noclip);
        var ops = s.Split("writeQword(mb + 0x10, 4)").Length - 1;
        Assert.Equal(2, ops);   // FLY_OP_SET_NOCLIP=4, one per block
    }

    [Fact]
    public void Both_blocks_trigger_the_fly_mailbox_command()
    {
        var s = FlyScriptGenerator.Generate(FlyScriptGenerator.FlyToggle.Enabled);
        var triggers = s.Split("writeInteger(mb + 0x00, 11)").Length - 1;
        Assert.Equal(2, triggers);   // CMD_FLY=11, one per block
    }

    [Fact]
    public void Is_self_contained_no_helper_file_dependency()
    {
        var s = FlyScriptGenerator.Generate(FlyScriptGenerator.FlyToggle.Enabled);
        Assert.DoesNotContain("findTableFile", s);
        Assert.Contains("g_invokeMailbox", s);
    }

    [Fact]
    public void Emits_debug_preamble_for_hygiene()
    {
        var s = FlyScriptGenerator.Generate(FlyScriptGenerator.FlyToggle.Enabled);
        Assert.Contains("local DEBUG = UE5_DEBUG or 0", s);
        Assert.Contains("dbg", s);
    }

    [Fact]
    public void Generate_is_lf_only_for_ce_compatibility()
    {
        Assert.DoesNotContain("\r", FlyScriptGenerator.Generate(FlyScriptGenerator.FlyToggle.Enabled));
        Assert.DoesNotContain("\r", FlyScriptGenerator.Generate(FlyScriptGenerator.FlyToggle.Noclip));
    }

    [Fact]
    public void Enable_with_preset_sets_preset_before_enabling()
    {
        // Without a preset, no SET_PRESET (op 2) call.
        Assert.DoesNotContain("writeQword(mb + 0x10, 2)",
            FlyScriptGenerator.Generate(FlyScriptGenerator.FlyToggle.Enabled));
        // With a preset, the ENABLE first fires FLY_OP_SET_PRESET (op 2).
        var s = FlyScriptGenerator.Generate(FlyScriptGenerator.FlyToggle.Enabled, 1);   // Numpad
        Assert.Contains("writeQword(mb + 0x10, 2)", s);   // FLY_OP_SET_PRESET
        Assert.Contains("writeQword(mb + 0x10, 0)", s);   // then FLY_OP_SET_ENABLED
    }

    [Fact]
    public void BuildBatchRows_returns_one_row_per_preset_plus_noclip()
    {
        var rows = FlyScriptGenerator.BuildBatchRows();
        Assert.Equal(FlyScriptGenerator.PresetNames.Length + 1, rows.Count);   // 3 presets + noclip
        Assert.All(rows, r => Assert.Equal("Fly", r.Category));
        Assert.All(rows, r => Assert.IsType<CtScriptRow>(r));
        Assert.Contains(rows, r => r.Description.Contains("WASD"));
        Assert.Contains(rows, r => r.Description.Contains("Numpad"));
        Assert.Contains(rows, r => r.Description.Contains("Arrows"));
        Assert.Contains(rows, r => r.Description.Contains("Noclip"));
    }

    // [R7-C-04] GodMode's [W2-CEGEN-MODAL] shape: an untick never puts a modal over the game, and a failed tick's
    // deferred untick (which runs [DISABLE]) does not show a SECOND dialog.
    [Theory]
    [InlineData("fly")]
    [InlineData("fly-preset")]
    [InlineData("noclip")]
    public void Disable_block_never_pops_a_modal(string which)
    {
        var s = which switch { "noclip" => FlyScriptGenerator.Generate(FlyScriptGenerator.FlyToggle.Noclip), "fly-preset" => FlyScriptGenerator.Generate(FlyScriptGenerator.FlyToggle.Enabled, 0), _ => FlyScriptGenerator.Generate(FlyScriptGenerator.FlyToggle.Enabled) };
        var disable = s[s.IndexOf("[DISABLE]", System.StringComparison.Ordinal)..];
        Assert.DoesNotContain("showMessage", disable);
        Assert.Contains("dbg('[Fly", disable);   // a DEBUG session still sees why it gave up
    }

    // The control: ticking still announces and unticks its bails -- the rule is [DISABLE]-only.
    [Theory]
    [InlineData("fly")]
    [InlineData("fly-preset")]
    [InlineData("noclip")]
    public void Enable_block_still_announces_and_unticks_its_bails(string which)
    {
        var s = which switch { "noclip" => FlyScriptGenerator.Generate(FlyScriptGenerator.FlyToggle.Noclip), "fly-preset" => FlyScriptGenerator.Generate(FlyScriptGenerator.FlyToggle.Enabled, 0), _ => FlyScriptGenerator.Generate(FlyScriptGenerator.FlyToggle.Enabled) };
        var enable = s[..s.IndexOf("[DISABLE]", System.StringComparison.Ordinal)];
        Assert.Contains("g_invokeMailbox not found", enable);
        Assert.Contains("showMessage", enable);
        Assert.Contains("memrec.Active = false", enable);
    }

}
