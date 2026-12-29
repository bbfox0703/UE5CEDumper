using System.Text.RegularExpressions;
using UE5DumpUI.Models;
using UE5DumpUI.Services;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// What a Cheat Engine record's checkbox says is true, run on CE's own Lua VM: two freeze records on one field, a
/// toggle whose OFF did not reach the DLL, and a start-up wait over a game that has exited.
/// </summary>
public class CeRecordTruthTests
{
    private static string Block(string script, string part)
    {
        int at = script.IndexOf(part, StringComparison.Ordinal);
        return Regex.Match(script[at..], @"\{\$lua\}\r?\n(.*?)\r?\n\{\$asm\}", RegexOptions.Singleline).Groups[1].Value;
    }

    private static string Run(string lua)
    {
        var (exit, output) = CeLua53Host.Run(lua);
        Assert.True(exit == 0, output);
        return output.Replace("\r\n", "\n");
    }

    // ── Two freeze records on one field ─────────────────────────────────────────────────────────────────────────

    /// <summary>Records 1 and 2 with their own scripts, ticked and unticked as CE does it: the tick is set after
    /// [ENABLE] has run, and unticking runs [DISABLE]. A freeze is its class, its value, and whether it still runs.</summary>
    private static string Freezes(string first, string second, string steps) => Run($$"""
        local TIMERS, RUNNING, PRINTS = {}, {}, {}
        local SRC = {
          { on = [==[{{Block(first, "[ENABLE]")}}]==], off = [==[{{Block(first, "[DISABLE]")}}]==] },
          { on = [==[{{Block(second, "[ENABLE]")}}]==], off = [==[{{Block(second, "[DISABLE]")}}]==] },
        }
        local FAILS, FOUND = false, 3
        local HELPER = 'function freezeProperty(cfg) return MAKE(cfg) end'
        function MAKE(cfg)
          local h = {}
          h.start = function() if FAILS then return false, 'no DLL' end RUNNING[h] = cfg.className .. '=' .. cfg.value return true, nil, FOUND, false end
          h.stop = function() RUNNING[h] = nil end
          return h
        end
        function findTableFile() return { Stream = { Size = #HELPER } } end
        function createStringStream() return { copyFrom = function() end, DataString = HELPER, destroy = function() end } end
        function createTimer() local t = { destroy = function(self) end } TIMERS[#TIMERS + 1] = t return t end
        function synchronize(f) f() end
        function getLuaEngine() return { Close = function() PRINTS = {} end } end   -- closed: nothing left to read
        function showMessage() end
        function print(...) PRINTS[#PRINTS + 1] = tostring((...)) end
        local function run(src, rec) assert(load('local syntaxcheck,memrec=...\n' .. src))(false, rec) end
        local TICKED, RECS = { false, false }, {}
        for i = 1, 2 do
          RECS[i] = setmetatable({ ID = 40 + i, Script = SRC[i].on }, {
            __index = function(_, k) if k == 'Active' then return TICKED[i] end end,
            __newindex = function(r, k, v)
              if k ~= 'Active' or v == TICKED[i] then return end
              run(v and SRC[i].on or SRC[i].off, r)
              TICKED[i] = v
            end })
        end
        function getAddressList()
          return { Count = #RECS, getMemoryRecord = function(i) return RECS[i + 1] end, getMemoryRecordByID = function(id) for _, r in ipairs(RECS) do if r.ID == id then return r end end end }
        end
        local function pump() local due = TIMERS TIMERS = {} for _, t in ipairs(due) do if t.OnTimer then t.OnTimer(t) end end end
        local function tick(i) RECS[i].Active = true pump() end
        local function untick(i) RECS[i].Active = false pump() end
        local function say(what)
          local r = {}
          for _, v in pairs(RUNNING) do r[#r + 1] = v end
          table.sort(r)
          io.write(what, ': ', tostring(TICKED[1]), ' ', tostring(TICKED[2]), ' [', table.concat(r, ' '), ']\n')
        end
        {{steps}}
        """);

    private static string Freeze(string cls, string value) => FreezeScriptGenerator.Generate(new FreezeScriptParams
    {
        ClassName = cls, PropertyName = "Health", PropertyOffset = 0x100, UeTypeName = "IntProperty", PropertySize = 4,
        BoolFieldMask = 0, BoolNative = false, ValueLiteral = value,
    });

    [Fact]
    public void A_second_freeze_on_one_field_takes_over_and_unticks_the_first()
    {
        var o = Freezes(Freeze("Pawn", "100"), Freeze("Pawn", "999"), """
            tick(1) say('one')
            tick(2) say('two')
            untick(2) say('off')
            tick(1) say('back')
            """);
        Assert.Equal("one: true false [Pawn=100]\ntwo: false true [Pawn=999]\noff: false false []\nback: true false [Pawn=100]\n", o);
    }

    [Fact]
    public void Freezes_narrowed_to_different_classes_run_side_by_side()
    {
        // The script tells the user to edit className to narrow it. Both were generated for one class.
        string pawn = Freeze("Pawn", "100");
        string hero = pawn.Replace("className          = 'Pawn'", "className          = 'Hero'");
        string enemy = pawn.Replace("className          = 'Pawn'", "className          = 'Enemy'");
        var o = Freezes(hero, enemy, "tick(1) tick(2) say('both') untick(1) say('second only') untick(2) say('none')");
        Assert.Equal("both: true true [Enemy=100 Hero=100]\nsecond only: false true [Enemy=100]\nnone: false false []\n", o);
    }

    [Fact]
    public void Freezes_with_a_filter_run_side_by_side()
    {
        // One class, two sets of instances: neither replaces the other.
        string mine = Freeze("Pawn", "100").Replace("-- filter = function(addr) return true end,", "filter = function(addr) return addr == 1 end,");
        string theirs = Freeze("Pawn", "1").Replace("-- filter = function(addr) return true end,", "filter = function(addr) return addr ~= 1 end,");
        Assert.Contains("filter = function(addr) return addr == 1", mine);
        Assert.Equal("both: true true [Pawn=1 Pawn=100]\n", Freezes(mine, theirs, "tick(1) tick(2) say('both')"));
    }

    [Fact]
    public void A_second_freeze_that_does_not_start_leaves_the_first_running()
        => Assert.Equal("first only: true false [Pawn=100]\n",
            Freezes(Freeze("Pawn", "100"), Freeze("Pawn", "999"), "tick(1) FAILS = true tick(2) say('first only')"));

    [Fact]
    public void What_the_second_freeze_has_to_say_stays_on_screen()
        => Assert.Equal("two: false true [Pawn=999]\nsaid: true\n", Freezes(Freeze("Pawn", "100"), Freeze("Pawn", "999"), """
            tick(1) FOUND = 0 tick(2) say('two')
            io.write('said: ', tostring(#PRINTS == 1 and PRINTS[1]:find('no live instances', 1, true) ~= nil), '\n')
            """));

    /// <summary>A freeze saved in a table before each record had its own handle: the slot is the field, in both blocks.
    /// Reduced to what touches the shared handles.</summary>
    private static string SavedFreeze(string cls, string value) => $$"""
        [ENABLE]
        {$lua}
        if syntaxcheck then return end
        _ue5_freeze_handles = _ue5_freeze_handles or {}
        local FREEZE_KEY = '{{cls}}::Health@0x100'
        if _ue5_freeze_handles[FREEZE_KEY] then
          pcall(_ue5_freeze_handles[FREEZE_KEY].stop)
          _ue5_freeze_handles[FREEZE_KEY] = nil
        end
        local h = MAKE({ className = '{{cls}}', value = {{value}}, memrec = memrec })
        _ue5_freeze_handles[FREEZE_KEY] = h
        h.start()
        {$asm}
        [DISABLE]
        {$lua}
        if syntaxcheck then return end
        _ue5_freeze_handles = _ue5_freeze_handles or {}
        local FREEZE_KEY = '{{cls}}::Health@0x100'
        local h = _ue5_freeze_handles[FREEZE_KEY]
        if h then
          pcall(h.stop)
          _ue5_freeze_handles[FREEZE_KEY] = nil
        end
        synchronize(function() getLuaEngine().Close() end)
        {$asm}
        """;

    [Fact]
    public void A_freeze_saved_by_an_older_build_never_runs_beside_a_new_one()
    {
        // The new one takes over, unticks the old one, and outlives that untick.
        Assert.Equal("new: false true [Pawn=999]\noff: false false []\n",
            Freezes(SavedFreeze("Pawn", "100"), Freeze("Pawn", "999"), "tick(1) tick(2) say('new') untick(2) say('off')"));
        // The old one takes over as it always did; it cannot untick a row, and the untick of that row leaves it alone.
        Assert.Equal("old: true true [Pawn=100]\nold only: true false [Pawn=100]\noff: false false []\n",
            Freezes(SavedFreeze("Pawn", "100"), Freeze("Pawn", "999"), "tick(2) tick(1) say('old') untick(2) say('old only') untick(1) say('off')"));
    }

    // ── An OFF that did not reach the DLL ───────────────────────────────────────────────────────────────────────

    public static TheoryData<string> Toggles => new() { "time", "movement", "gravity", "god", "camera", "fly", "foreground", "see-through" };

    private static string Toggle(string which) => which switch
    {
        "time" => TimeDilationScriptGenerator.Generate(TimeDilationScriptGenerator.Target.Global, 0.5),
        "movement" => MovementScriptGenerator.Generate(MovementScriptGenerator.Knob.WalkSpeed, 2.0),
        "gravity" => MovementScriptGenerator.GenerateGravityDirection(0, 0, 1),
        "god" => ProtectionScriptGenerator.Generate(),
        "camera" => DebugCameraScriptGenerator.Generate(),
        "fly" => FlyScriptGenerator.Generate(FlyScriptGenerator.FlyToggle.Enabled),
        "foreground" => ForegroundScriptGenerator.Generate(),
        _ => SeeThroughScriptGenerator.Generate(),
    };

    /// <summary>The record is unticked over a mailbox in the given state: what is printed, and how many windows opened
    /// or closed.</summary>
    private static string Untick(string which, string mailbox) => Run($$"""
        local MEM = { [0x2000] = {{CeMailboxLayout.ContractMagic}}, [0x2004] = {{CeMailboxLayout.ContractVersion}}, [0x2008] = 1 }
        local TICK, CLOSED, DIALOGS, PRINTS = 0, 0, 0, {}
        local MODE = '{{mailbox}}'
        function getAddressSafe(n) return n == 'g_invokeMailbox' and 0x1000 or n == 'g_mailboxContract' and 0x2000 or nil end
        function readInteger(a)
          if a >= 0x2000 then return MEM[a] end
          if MODE == 'gone' then return nil end
          if a == 0x1000 then return MODE == 'busy' and 7 or 0 end
          if a == 0x1000 + {{CeMailboxLayout.OffStatus}} then return MODE == 'answers' and {{CeMailboxLayout.StatusDone}} or {{CeMailboxLayout.StatusProcessing}} end
          if a == 0x1000 + {{CeMailboxLayout.OffInitState}} then return MODE == 'stopped' and {{CeMailboxLayout.InitIdle}} or {{CeMailboxLayout.InitReady}} end
          return 0
        end
        function writeInteger() end writeQword = writeInteger writeDouble = writeInteger writeFloat = writeInteger writeBytes = writeInteger
        function getTickCount() TICK = TICK + 500 return TICK end
        function sleep() end
        function processMessages() end
        function reinitializeSymbolhandler() end
        function showMessage() DIALOGS = DIALOGS + 1 end
        function synchronize(f) f() end
        function getLuaEngine() return { Close = function() CLOSED = CLOSED + 1 end } end
        function print(s) PRINTS[#PRINTS + 1] = tostring(s) end
        assert(load('local syntaxcheck,memrec=...\n' .. [==[{{Block(Toggle(which), "[DISABLE]")}}]==]))(false, { ID = 1 })
        io.write('dialogs=', DIALOGS, ' closed=', CLOSED, ' prints=', #PRINTS, ' ', table.concat(PRINTS, ' | '), '\n')
        """);

    [Theory]
    [MemberData(nameof(Toggles))]
    public void An_untick_the_DLL_did_not_take_says_so(string which)
    {
        foreach (string state in new[] { "busy", "wedged" })
        {
            string o = Untick(which, state);
            Assert.StartsWith("dialogs=0 closed=0 prints=1 ", o);      // never a dialog over the game
            Assert.Contains("may still be on", o);
            Assert.Contains("untick", o);
        }
        // Controls: nothing to say when it went through, and nothing is left on in a game that has exited.
        Assert.StartsWith("dialogs=0 closed=1 prints=0", Untick(which, "answers"));
        Assert.StartsWith("dialogs=0 closed=0 prints=0", Untick(which, "gone"));
        // A DLL that was stopped let go of everything it held, and no longer answers: ticking again would not help.
        Assert.StartsWith("dialogs=0 closed=0 prints=0", Untick(which, "stopped"));
    }

    // ── The start-up wait ───────────────────────────────────────────────────────────────────────────────────────

    /// <summary>The wait both generators emit, over a mailbox that reads as <paramref name="reads"/> says at each poll
    /// (the last one repeats; nil: unreadable).</summary>
    private static string Wait(string reads)
    {
        var sb = new System.Text.StringBuilder();
        CeReadinessLua.AppendPollLoop(sb);
        return Run($$"""
            local AT, PUMPS = 0, 0
            local LAST = select('#', {{reads}})
            local ALL = table.pack({{reads}})
            function getAddress() return 0x1000 end
            function readInteger() AT = math.min(AT + 1, LAST) return ALL[AT] end
            function sleep() end
            function processMessagesPaintOnly() PUMPS = PUMPS + 1 end
            function processMessages() error('paint only is preferred') end
            {{sb}}
            io.write('state=', tostring(state), ' gone=', tostring(gone), ' waited=', waited, ' pumped=', tostring(PUMPS * {{CeReadinessLua.PollIntervalMs}} == waited), '\n')
            """);
    }

    [Fact]
    public void A_wait_over_a_game_that_exited_ends_and_knows_it()
    {
        Assert.Equal("state=1 gone=true waited=1500 pumped=true\n", Wait("1, 1, nil"));
        // Controls: one unreadable poll is no exit, and a start-up that never ends is a timeout.
        Assert.Equal("state=2 gone=false waited=750 pumped=true\n", Wait("1, nil, 1, 2"));
        Assert.Equal($"state=1 gone=false waited={CeReadinessLua.ReadyTimeoutMs} pumped=true\n", Wait("1"));
    }

    [Theory]
    [InlineData(true)]
    [InlineData(false)]
    public void Both_routes_say_the_game_exited(bool autorun)
    {
        string s = autorun ? CeAutorunScriptGenerator.Generate(@"C:\T\UE5Dumper.dll") : CeInjectScriptGenerator.Generate(@"C:\T\UE5Dumper.dll");
        int gone = s.IndexOf("if gone then", StringComparison.Ordinal);
        int timedOut = s.IndexOf("Timed out waiting", StringComparison.Ordinal);
        Assert.True(gone > 0 && gone < timedOut, "asked before the timeout is named");
        string said = s[gone..s.IndexOf("return", gone, StringComparison.Ordinal)];
        Assert.Contains("exited", said);
        Assert.DoesNotContain("AOB", said);
    }
}
