using System.Linq;
using System.Text;
using System.Text.RegularExpressions;
using UE5DumpUI.Models;
using UE5DumpUI.Services;
using Xunit;

namespace UE5DumpUI.Tests;

public class StandaloneTrainerScriptGeneratorTests
{
    private static TrainerOffsets Usable() => new()
    {
        Code = 0,
        Chain =
        {
            new TrainerChainHop { Field = "OwningGameInstance", Offset = 0x1B8, Deref = true },
            new TrainerChainHop { Field = "LocalPlayers",       Offset = 0x38,  Deref = true },
            new TrainerChainHop { Field = "LocalPlayers[0]",    Offset = 0x0,   Deref = true },
            new TrainerChainHop { Field = "PlayerController",   Offset = 0x30,  Deref = true },
            new TrainerChainHop { Field = "Pawn",               Offset = 0x2A8, Deref = true },
        },
        PawnToRoot = 0x1A0, RootToRelLoc = 0x120, FVectorWidth = 24,
        PawnToCmc = 0x520, WalkSpeedOff = 0x1B0, GravityOff = 0x100, JumpOff = 0x1A4,
        CtrlRotOff = 0x2C8, CtrlRotSize = 24, PawnToController = 0x210,
        MoveModeOff = 0x1F4, VelocityOff = 0x160, VelocitySize = 24,
        GodBits = { new TrainerProtectBit { Name = "bCanBeDamaged", ByteOffset = 0x9C, Mask = 0x1, Protect = 0 } },
        Module = "Game.exe", GWorldAob = "48 8B 1D ?? ?? ?? ??", GWorldAobPos = 3, GWorldAobLen = 7,
    };

    /// <summary>Setup is first because the user ticks it before anything else. Nothing is ticked on arrival
    /// ([AOBM-TRAINER-SETUP-MODAL]); <c>TeleportViewModelTests</c> pins that on the push.</summary>
    [Fact]
    public void Setup_is_the_first_entry()
    {
        var entries = StandaloneTrainerScriptGenerator.Generate(Usable());
        Assert.Equal(StandaloneTrainerScriptGenerator.SetupDescription, entries[0].Description);
        Assert.Single(entries, e => e.Description == StandaloneTrainerScriptGenerator.SetupDescription);
    }

    [Fact]
    public void Setup_bakes_gworld_aob_and_the_full_chain()
    {
        var setup = StandaloneTrainerScriptGenerator.Generate(Usable())[0].Script;
        Assert.Contains("aob = '48 8B 1D ?? ?? ?? ??'", setup);
        Assert.Contains("pos = 3, aoblen = 7", setup);
        Assert.Contains("module = 'Game.exe'", setup);
        // Every chain hop baked as (offset, deref).
        Assert.Contains("off = 0x1B8, deref = true", setup);   // OwningGameInstance
        Assert.Contains("off = 0x2A8, deref = true", setup);   // Pawn
    }

    [Fact]
    public void Setup_bakes_field_offsets_and_lwc_width()
    {
        var setup = StandaloneTrainerScriptGenerator.Generate(Usable())[0].Script;
        Assert.Contains("rootOff = 0x1A0", setup);
        Assert.Contains("relLocOff = 0x120", setup);
        Assert.Contains("vecWidth = 8", setup);                // 24-byte FVector -> double
        Assert.Contains("cmcOff = 0x520", setup);
        Assert.Contains("maxWalkOff = 0x1B0", setup);
        Assert.Contains("off = 0x9C, mask = 0x1, protect = 0", setup);   // bCanBeDamaged bit
    }

    [Fact]
    public void Float_fvector_yields_element_width_4()
    {
        var o = Usable();
        o.FVectorWidth = 12;   // UE4 float FVector
        var setup = StandaloneTrainerScriptGenerator.Generate(o)[0].Script;
        Assert.Contains("vecWidth = 4", setup);
    }

    [Fact]
    public void All_features_present_when_offsets_resolve()
    {
        var descs = StandaloneTrainerScriptGenerator.Generate(Usable()).Select(e => e.Description).ToList();
        Assert.Contains(descs, d => d.Contains("Move Speed"));
        Assert.Contains(descs, d => d.Contains("Gravity"));
        Assert.Contains(descs, d => d.Contains("Super Jump"));
        Assert.Contains(descs, d => d.Contains("God Mode"));
        Assert.Contains(descs, d => d.Contains("TP Save"));
        Assert.Contains(descs, d => d.Contains("TP Recall"));
    }

    [Fact]
    public void Move_speed_omitted_when_walkspeed_offset_missing()
    {
        var o = Usable();
        o.WalkSpeedOff = -1;
        var descs = StandaloneTrainerScriptGenerator.Generate(o).Select(e => e.Description).ToList();
        Assert.DoesNotContain(descs, d => d.Contains("Move Speed"));
        // Gravity still present (its offset resolved) — omission is per-feature.
        Assert.Contains(descs, d => d.Contains("Gravity"));
    }

    [Fact]
    public void Fly_present_per_preset_and_bakes_config()
    {
        var entries = StandaloneTrainerScriptGenerator.Generate(Usable());
        var fly = entries.Where(e => e.Description.Contains("Fly")).ToList();
        Assert.Equal(3, fly.Count);   // WASD / Numpad / Arrows
        var setup = entries[0].Script;
        Assert.Contains("moveModeOff = 0x1F4", setup);
        Assert.Contains("velOff = 0x160", setup);
        Assert.Contains("controllerOff = 0x210", setup);
        Assert.Contains("flySpeed = 1200", setup);
        var wasd = fly.First(e => e.Description.Contains("WASD")).Script;
        Assert.Contains("writeByte(c + UE5T.moveModeOff, 5)", wasd);   // force MOVE_Flying
        Assert.Contains("isKeyPressed(0x57)", wasd);                   // W = forward
        // Keys only drive movement while the game is foreground (else hover).
        Assert.Contains("getForegroundProcess() == getOpenedProcessID()", wasd);
        // Each preset bakes its own key set.
        Assert.Contains("isKeyPressed(0x68)", fly.First(e => e.Description.Contains("Numpad")).Script);   // Num8
        Assert.Contains("isKeyPressed(0x26)", fly.First(e => e.Description.Contains("Arrows")).Script);    // Up arrow
    }

    [Fact]
    public void Fly_omitted_when_move_mode_offset_missing()
    {
        var o = Usable();
        o.MoveModeOff = -1;
        var descs = StandaloneTrainerScriptGenerator.Generate(o).Select(e => e.Description).ToList();
        Assert.DoesNotContain(descs, d => d.Contains("Fly"));
        Assert.Contains(descs, d => d.Contains("Move Speed"));   // per-feature omission
    }

    [Fact]
    public void God_mode_omitted_when_no_protection_bit()
    {
        var o = Usable();
        o.GodBits.Clear();
        var descs = StandaloneTrainerScriptGenerator.Generate(o).Select(e => e.Description).ToList();
        Assert.DoesNotContain(descs, d => d.Contains("God Mode"));
    }

    [Fact]
    public void Movement_disable_restores_captured_base()
    {
        var setup = StandaloneTrainerScriptGenerator.Generate(Usable())[0].Script;
        // stopKnob must write the captured natural base back (so DISABLE reverts,
        // and a later re-enable can't re-capture a forced value).
        Assert.Contains("writeFloat(c + off, base)", setup);
        Assert.Contains("UE5T[key..'_off'] = off", setup);
    }

    [Theory]
    [InlineData(true)]    // Setup first, while both are on
    [InlineData(false)]   // control: each record on its own, then Setup
    public void Unticking_Setup_restores_Fly_and_God_Mode_on_CEs_VM(bool setupFirst)
    {
        var entries = StandaloneTrainerScriptGenerator.Generate(Usable());
        string Lua(string description, string section)
        {
            string s = entries.First(e => e.Description.Contains(description, System.StringComparison.Ordinal)).Script;
            s = s[s.IndexOf(section, System.StringComparison.Ordinal)..];
            return Regex.Match(s, @"\{\$lua\}\r?\n(.*?)\r?\n\{\$asm\}", RegexOptions.Singleline).Groups[1].Value;
        }
        string setup = Lua("Setup", "[ENABLE]");
        string config = setup[setup.IndexOf("UE5T = {", System.StringComparison.Ordinal)..];
        config = config[..(config.IndexOf("\n}\n", System.StringComparison.Ordinal) + 3)];
        string globals = setup[setup.IndexOf("function UE5T_pawn()", System.StringComparison.Ordinal)..];
        globals = globals[..globals.IndexOf("UE5T_ready = true", System.StringComparison.Ordinal)];

        string lua = $$"""
            local M = { ue5t_gworld = 0x10000, [0x10000 + 0x1B8] = 0x20000, [0x20000 + 0x38] = 0x30000, [0x30000] = 0x40000,
                        [0x40000 + 0x30] = 0x50000, [0x50000 + 0x2A8] = 0x60000, [0x60000 + 0x520] = 0x70000,
                        [0x60000 + 0x9C] = 0x03, [0x70000 + 0x1F4] = 1 }
            local PAWN, CMC = 0x60000, 0x70000
            local function rd(a) return M[a] end
            local function wr(a, v) M[a] = v end
            readQword, readByte, readFloat, readDouble = rd, rd, rd, rd
            writeByte, writeFloat, writeDouble = wr, wr, wr
            local TIMERS = {}
            function createTimer() local t = {} t.destroy = function() t.dead = true end TIMERS[#TIMERS + 1] = t return t end
            local function tick() for _, t in ipairs(TIMERS) do if not t.dead and t.Enabled then t.OnTimer(t) end end end
            function isKeyPressed(k) return k == 0x5A end          -- Z, up
            function getForegroundProcess() return 1 end
            function getOpenedProcessID() return 1 end
            function synchronize(f) f() end
            function unregisterSymbol(s) M[s] = nil end
            function getLuaEngine() return { Close = function() end } end
            function showMessage(m) error(m) end
            {{config}}
            {{globals}}
            UE5T_ready = true
            local function run(name, src) assert(load('local syntaxcheck,memrec=...\n' .. src, name))(false, { Active = true, ID = 1 }) end
            run('god on', [==[{{Lua("God Mode", "[ENABLE]")}}]==])
            run('fly on', [==[{{Lua("WASD", "[ENABLE]")}}]==])
            tick()
            local function state(at)
              print(at .. ' mode=' .. M[CMC + 0x1F4] .. ' vz=' .. string.format('%d', M[CMC + 0x160 + 16]) .. ' bits=' .. M[PAWN + 0x9C])
            end
            state('on')
            local setupOff = [==[{{Lua("Setup", "[DISABLE]")}}]==]
            local flyOff, godOff = [==[{{Lua("WASD", "[DISABLE]")}}]==], [==[{{Lua("God Mode", "[DISABLE]")}}]==]
            if {{(setupFirst ? "true" : "false")}} then run('setup off', setupOff) tick() state('setup') run('fly off', flyOff) run('god off', godOff)
            else run('fly off', flyOff) run('god off', godOff) tick() state('setup') run('setup off', setupOff) end
            tick()
            state('all')
            print('symbol=' .. tostring(M.ue5t_gworld))
            M.ue5t_gworld, UE5T_ready = 0x10000, true
            run('fly on', [==[{{Lua("WASD", "[ENABLE]")}}]==]) tick()
            run('numpad on', [==[{{Lua("Numpad", "[ENABLE]")}}]==]) tick()
            assert(M[CMC + 0x1F4] == 5, 'control: the second preset flies')
            run('setup off', setupOff) tick()
            state('switched')
            """;
        var (exit, output) = CeLua53Host.Run(lua);
        Assert.True(exit == 0, output);
        Assert.Contains("on mode=5 vz=1200 bits=2", output);       // both took hold
        Assert.Contains("setup mode=1 vz=0 bits=3", output);       // walking again, still, damageable, the sibling bit kept
        Assert.Contains("all mode=1 vz=0 bits=3", output);         // and nothing re-applies it
        Assert.Contains("symbol=nil", output);
        // A second preset takes Fly over: what it calls the natural mode must not be the first one's flying.
        Assert.Contains("switched mode=1 vz=0", output);
    }

    [Fact]
    public void Unticking_Setup_alone_writes_nothing_the_trainer_never_applied()
    {
        // The protection bit and the movement mode belong to the game while God Mode and Fly are off: only a record
        // that applied something is undone.
        string setup = StandaloneTrainerScriptGenerator.Generate(Usable())[0].Script;
        string off = setup[setup.IndexOf("[DISABLE]", System.StringComparison.Ordinal)..];
        Assert.Matches(new Regex(@"if t then\n[^\n]*god_timer = nil\n\s*UE5T_restoreGod\(\)\n\s*end"), off);
        Assert.Matches(new Regex(@"if ft then\n[^\n]*fly_timer = nil\n\s*UE5T_restoreFly\(\)\n\s*end"), off);
        Assert.True(off.IndexOf("UE5T_restoreFly", System.StringComparison.Ordinal)
                    < off.IndexOf("unregisterSymbol", System.StringComparison.Ordinal), "the pawn is found through the symbol");
    }

    [Fact]
    public void Tp_entries_are_momentary_via_untick()
    {
        var save = StandaloneTrainerScriptGenerator.Generate(Usable())
            .First(e => e.Description.Contains("TP Save")).Script;
        Assert.Contains("getMemoryRecordByDescription", save);
        Assert.Contains("mr.Active = false", save);
    }

    // [INVOKE-SAMPLE-UNTICK-BEFORE-MODAL] A momentary row unticks itself from a 50 ms timer. Armed above the bail-outs, the
    // timer would fire INSIDE their showMessage -- a modal pumps timers -- while CE has not yet ticked the row, so the
    // untick would be the no-op [FREEZEUNTICK-2026-08-20] describes and a failed TP Save / Recall would stay ticked. The
    // untick is armed after every message, and no path returns before it. Negative control: arm it first and this fails.
    [Theory]
    [InlineData("TP Save")]
    [InlineData("TP Recall")]
    public void Tp_entries_arm_their_untick_after_every_message_and_on_every_path(string which)
    {
        var script = StandaloneTrainerScriptGenerator.Generate(Usable())
            .First(e => e.Description.Contains(which)).Script.Replace("\r\n", "\n");
        var enable = script[..script.IndexOf("[DISABLE]", System.StringComparison.Ordinal)];
        int untick = enable.IndexOf("createTimer(50", System.StringComparison.Ordinal);
        Assert.True(untick > 0, "no untick");
        Assert.True(untick > enable.LastIndexOf("showMessage(", System.StringComparison.Ordinal),
            "the untick is armed before a message");
        var before = enable[..untick].Split('\n').Where(l => !l.Contains("syntaxcheck", System.StringComparison.Ordinal));
        Assert.DoesNotContain(before, l => Regex.IsMatch(l, @"\breturn\b"));
    }

    [Fact]
    public void Aob_scan_failure_aborts_before_close_no_fallback()
    {
        var setup = StandaloneTrainerScriptGenerator.Generate(Usable())[0].Script;
        // On AOB miss: surface + return, and there is no hardcoded-base fallback.
        Assert.Contains("AOB scan FAILED", setup);
        Assert.DoesNotContain("tonumber('", setup);   // no baked absolute address fallback
    }

    [Fact]
    public void Every_entry_carries_the_project_attribution_url()
    {
        foreach (var e in StandaloneTrainerScriptGenerator.Generate(Usable()))
            Assert.Contains("https://github.com/bbfox0703/UE5CEDumper", e.Script);
    }

    [Fact]
    public void Tp_entries_note_they_are_weaker_than_the_dll()
    {
        var entries = StandaloneTrainerScriptGenerator.Generate(Usable());
        foreach (var e in entries.Where(e => e.Description.Contains("TP ")))
        {
            Assert.Contains("RAW memory write", e.Script);
            Assert.Contains("WEAKER than the in-app Teleport", e.Script);
        }
    }

    [Fact]
    public void Every_entry_has_enable_and_disable_and_is_lf_only()
    {
        foreach (var e in StandaloneTrainerScriptGenerator.Generate(Usable()))
        {
            Assert.Contains("[ENABLE]", e.Script);
            Assert.Contains("[DISABLE]", e.Script);
            Assert.DoesNotContain("\r", e.Script);   // CE wants LF-only
        }
    }

    [Fact]
    public void Bit_ops_are_arithmetic_not_ce_bitwise_helpers()
    {
        // CE Lua has no bAnd/bOr/bNot — the generator must use arithmetic.
        var setup = StandaloneTrainerScriptGenerator.Generate(Usable())[0].Script;
        Assert.Contains("math.floor(b / mask) % 2", setup);
        Assert.DoesNotContain("bAnd(", setup);
        Assert.DoesNotContain("bOr(", setup);
    }

    [Fact]
    public void An_apostrophe_in_the_exe_name_is_escaped()
    {
        // [PATH-TRAINER-APOSTROPHE] LuaModule is a name-derived Lua literal and goes through EscapeLuaString:
        // unescaped, module = 'Tony's-Win64-Shipping.exe' is a syntax error on CE's VM and Setup cannot enable.
        var o = Usable();
        o.Module = "Tony's-Win64-Shipping.exe";
        var setup = StandaloneTrainerScriptGenerator.Generate(o)[0].Script;
        Assert.Contains(@"module = 'Tony\'s-Win64-Shipping.exe',", setup);
        Assert.DoesNotContain("module = 'Tony's", setup);
    }

    [Theory]
    [InlineData("Tony's-Win64-Shipping.exe")]
    [InlineData("Tony's&Jerry-Win64-Shipping.exe")]
    [InlineData("功夫-Win64-Shipping.exe")]
    public void Every_entry_compiles_on_CEs_VM_and_the_module_literal_reads_back(string exe)
    {
        // The apostrophe test above pins the escape by its TEXT only. This compiles
        // every {$lua} block of every entry on CE's own VM, then evaluates the baked literal. Skips where the host is
        // not built (CeLua53Host).
        var o = Usable();
        o.Module = exe;
        var entries = StandaloneTrainerScriptGenerator.Generate(o);
        var sb = new StringBuilder();
        int n = 0;
        foreach (var e in entries)
            foreach (Match m in Regex.Matches(e.Script, @"\{\$lua\}\r?\n(.*?)\r?\n\{\$asm\}", RegexOptions.Singleline))
                sb.Append($"assert(load([==[{m.Groups[1].Value}]==], 'chunk{n++}'))\n");
        Assert.True(n >= entries.Count, $"{n} Lua block(s) in {entries.Count} entries");
        string rhs = Regex.Match(entries[0].Script, @"module = ('(?:[^'\\]|\\.)*'),").Groups[1].Value;
        sb.Append($"local v = {rhs}\nprint('MODULE=' .. v)\n");

        var (exit, output) = CeLua53Host.Run(sb.ToString());
        Assert.True(exit == 0, output);
        Assert.Contains("MODULE=" + exe, output);
    }
}
