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
        globals = globals[..globals.IndexOf("-- End what an earlier Setup", System.StringComparison.Ordinal)];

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
            function getAddressList() return { getMemoryRecordByID = function() return nil end } end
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

    /// <summary>One Cheat Engine session running the emitted records: <c>rec(i)</c> is a new row of entry i,
    /// <c>tick</c>/<c>untick</c> are the user's clicks, <c>timers()</c> lets every live timer fire once, and
    /// <c>restart()</c> is a new game process, on which CE unticks every row without running its script.</summary>
    private static string RunSession(string scenario)
    {
        var src = new System.Text.StringBuilder($"local SRC, DESC = {{}}, '{StandaloneTrainerScriptGenerator.SetupDescription}'\n");
        foreach (var e in StandaloneTrainerScriptGenerator.Generate(Usable()))
        {
            string Block(string head) => System.Text.RegularExpressions.Regex.Match(e.Script,
                head + @"\]\n\{\$lua\}\n(.*?)\n\{\$asm\}", System.Text.RegularExpressions.RegexOptions.Singleline).Groups[1].Value
                .Replace("ue5_scan_module(mod, UE5T.aob)", "'500000'");
            src.Append("SRC['").Append(e.Description).Append("'] = { on = [==[").Append(Block(@"\[ENABLE"))
               .Append("]==], off = [==[").Append(Block(@"\[DISABLE")).Append("]==] }\n");
        }
        var (exit, output) = CeLua53Host.Run(src + """
            local PID, Q, FL, BY, SYM, TIMERS, ROWS, NEXT = 100, {}, {}, {}, {}, {}, {}, 0
            local SLOT, C, P = 0x500000 + 0x100 + 7, 0x7000, 0x6000
            local function world()
              Q = { [SLOT] = 0x1000, [0x11B8] = 0x2000, [0x2038] = 0x3000, [0x3000] = 0x4000, [0x4030] = 0x5000,
                    [0x52A8] = P, [P + 0x520] = C }
              FL, BY = { [C + 0x1B0] = 600.0 }, { [P + 0x9C] = 1 }
            end
            world()
            function getOpenedProcessID() return PID end
            function synchronize(f) f() end
            function enumModules() return { { Name = 'Game.exe', Address = 0x400000, Size = 0x1000 } } end
            function ansiToUTF8(s) return s end
            function readInteger() return 0x100 end
            function readQword(a) return Q[SYM[a] or a] end
            function readFloat(a) return FL[a] end
            function writeFloat(a, v) FL[a] = v end
            readDouble, writeDouble = readFloat, writeFloat
            function readByte(a) return BY[a] end
            function writeByte(a, v) BY[a] = v end
            function registerSymbol(n, a) SYM[n] = a end
            function unregisterSymbol(n) SYM[n] = nil end
            function getLuaEngine() return { Close = function() end } end
            function showMessage(m) print('dialog: ' .. m) end
            function createTimer() local t = {} t.destroy = function() TIMERS[t] = nil end TIMERS[t] = true return t end
            local function run(src, mr) assert(load('local syntaxcheck,memrec=...\n' .. src))(false, mr) end
            local function rec(name)
              NEXT = NEXT + 1
              local on, id = false, NEXT
              local mr = setmetatable({}, {
                __index = function(_, k)
                  if k == 'ID' then return id elseif k == 'Active' then return on elseif k == 'Script' then return 'UE5T' end
                  if k == 'disableWithoutExecute' then return function() on = false end end
                end,
                __newindex = function(self, k, v)
                  if k ~= 'Active' or v == on then return end
                  if v then run(SRC[name].on, self) on = true else on = false run(SRC[name].off, self) end
                end })
              ROWS[id] = mr
              return mr
            end
            function getAddressList() return { getMemoryRecordByID = function(id) return ROWS[id] end } end
            local function tick(mr) mr.Active = true end
            local function untick(mr) mr.Active = false end
            local function timers() local l = {} for t in pairs(TIMERS) do l[#l + 1] = t end for _, t in ipairs(l) do t.OnTimer(t) end end
            local function restart() PID = PID + 1 world() for _, mr in pairs(ROWS) do mr.disableWithoutExecute() end end
            local function open() ROWS = {} end   -- File > Open: the rows go, no [DISABLE] runs
            local function fire()   -- the timers that are no cheat's: a refused row's own untick
              local held, due = {}, {}
              for _, v in pairs(UE5T or {}) do held[v] = true end
              for t in pairs(TIMERS) do if not held[t] then due[#due + 1] = t end end
              for _, t in ipairs(due) do t.OnTimer(t) end
            end
            local function speed() timers() return math.floor(FL[C + 0x1B0] + 0.5) end
            local SETUP, SPEED, GOD = DESC, 'UE5 Trainer: Move Speed x3', 'UE5 Trainer: God Mode'

            """ + scenario);
        Assert.True(exit == 0, output);
        return output.Replace("\r\n", "\n");
    }

    // [TRAINER-SETUP-AGAIN-2026-12-29] The trainer's state and timers are CE's, not the table's: they outlive the game's
    // process and a File > Open, and Setup starts anew.
    [Theory]
    [InlineData("restart()")]
    [InlineData("open() setup, fast = rec(SETUP), rec(SPEED)")]
    public void Ticking_Setup_again_ends_what_the_last_one_started(string between)
    {
        var o = RunSession($$"""
            local setup, fast = rec(SETUP), rec(SPEED)
            tick(setup) tick(fast)
            print('ticked ' .. speed())
            {{between}}
            tick(setup)
            print('setup again ' .. speed())
            tick(fast)
            print('ticked again ' .. speed())
            untick(fast)
            print('unticked ' .. speed())
            """);
        Assert.Equal("ticked 1800\nsetup again 600\nticked again 1800\nunticked 600\n", o);
    }

    // [TRAINER-SETUP-UNTICK-2026-12-29] Unticking Setup turns every cheat off, so no row may go on saying it is on.
    [Fact]
    public void Unticking_Setup_unticks_the_rows_it_turned_off()
    {
        var o = RunSession("""
            local setup, fast, god = rec(SETUP), rec(SPEED), rec(GOD)
            tick(setup) tick(fast) tick(god)
            print(speed(), BY[P + 0x9C])
            untick(setup)
            print(speed(), BY[P + 0x9C], fast.Active, god.Active)
            tick(setup) tick(fast)
            print(speed(), BY[P + 0x9C], fast.Active, god.Active)
            """);
        Assert.Equal("1800\t0\n600\t1\tfalse\tfalse\n1800\t1\ttrue\tfalse\n", o);
    }

    // Setup starts anew, so a row of the last one is off, and says so: pushed twice, or ticked before Setup after a restart.
    [Fact]
    public void Ticking_Setup_again_unticks_the_rows_of_the_last_one()
    {
        var o = RunSession("""
            local setup, fast = rec(SETUP), rec(SPEED)
            tick(setup) tick(fast)
            local setup2 = rec(SETUP)
            tick(setup2)
            print(speed(), setup.Active, fast.Active, setup2.Active)
            restart()
            tick(fast)
            fire()
            print(speed(), fast.Active)
            tick(setup2) tick(fast)
            print(speed(), fast.Active)
            """);
        Assert.Equal("600\tfalse\tfalse\ttrue\ndialog: [UE5 Trainer] Enable Setup first.\n600\tfalse\n1800\ttrue\n", o);
    }

    // The table before may be one of an older version of this tool: its UE5T has no rows and no pid, and that version had no
    // restore functions. What its God Mode and Fly hold is put back all the same.
    [Fact]
    public void Setup_takes_over_from_a_trainer_of_an_older_version()
    {
        var o = RunSession("""
            local stopped = 0
            local setup, fast = rec(SETUP), rec(SPEED)
            tick(setup)
            UE5T_restoreGod, UE5T_restoreFly, UE5T.pid, UE5T.rows = nil, nil, nil, nil
            local mode = C + UE5T.moveModeOff
            BY[mode], BY[P + 0x9C] = 5, 0
            UE5T.fly_pawn, UE5T.fly_baseMode, UE5T.fly_preset = P, 1, 1
            UE5T.god_timer = { destroy = function() stopped = stopped + 1 end }
            UE5T.fly_timer = { destroy = function() stopped = stopped + 1 end }
            setup.disableWithoutExecute()
            tick(fast) fire()
            print(fast.Active, next(TIMERS) == nil)
            tick(setup) tick(fast)
            print(speed(), stopped, setup.Active, fast.Active, BY[mode], BY[P + 0x9C])
            """);
        Assert.Equal("dialog: [UE5 Trainer] Enable Setup first.\nfalse\ttrue\n1800\t2\ttrue\ttrue\t1\t1\n", o);
    }

    // CE gives a new record the ID after the highest, so a deleted row's ID comes back on one that is not ours.
    [Fact]
    public void Unticking_Setup_leaves_a_record_that_took_a_rows_ID()
    {
        var o = RunSession("""
            local setup, fast, god = rec(SETUP), rec(SPEED), rec(GOD)
            tick(setup) tick(fast) untick(fast) tick(god)
            local mine = { ID = 2, Active = true, Script = 'UE5T', disableWithoutExecute = function() print('unticked') end }
            local other = { ID = 3, Active = true, Script = 'my own script', disableWithoutExecute = function() print('unticked') end }
            ROWS[2], ROWS[3] = mine, other
            untick(setup)
            print(setup.Active)
            """);
        Assert.Equal("false\n", o);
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
