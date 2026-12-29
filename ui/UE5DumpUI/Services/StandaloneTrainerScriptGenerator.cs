using System.Collections.Generic;
using System.Globalization;
using System.Text;
using UE5DumpUI.Models;

namespace UE5DumpUI.Services;

/// <summary>One generated CE address-list entry (an [ENABLE]/[DISABLE] AA script).
/// <para>It carries no activation flag: whether a record lands ticked is decided where it is pushed, and a trainer
/// entry must land unticked, Setup included ([AOBM-TRAINER-SETUP-MODAL]).</para></summary>
public readonly record struct TrainerEntry(string Description, string Script);

/// <summary>
/// Emits a NO-DLL standalone CE-Lua trainer for ONE game+version from baked
/// offsets. Each entry is a self-contained
/// [ENABLE]/[DISABLE] AA script pushed into CE via AOBMaker's CreateAAScript; all
/// entries share the CE Lua state, so the Setup entry defines globals the feature
/// entries reuse. The trainer re-walks [[GWorld]+..] every tick (restart/respawn
/// safe) and re-asserts via CE timers — the freeze half the DLL's worker does on the DLL path.
///
/// Portable subset only: features that are direct memory reads/writes of baked
/// offsets. Anything needing a game-thread ProcessEvent
/// call (cursor-trace TP, StopMovement settle, POV set) stays DLL-only by design.
/// Follows the CE-Lua output-hygiene MUST-rule via <see cref="CeLuaHygiene"/>.
/// </summary>
public static class StandaloneTrainerScriptGenerator
{
    // ⛔ DO NOT LOCALIZE: a CE record's Description is how the emitted Lua finds it (getMemoryRecordByDescription), and
    // how a saved table names it. [I18N-READINESS-2026-11-04]
    public const string SetupDescription = "UE5 Trainer: Setup (tick this first)";
    private const string SaveDescription = "UE5 Trainer: TP Save position";
    private const string RecallDescription = "UE5 Trainer: TP Recall position";

    private const string Close = CeLuaHygiene.CloseCall;

    /// <summary>Build the ordered trainer entries. Setup is first: the user ticks it before anything else
    /// (it AOB-scans GWorld + defines globals); the rest are opt-in toggles that
    /// no-op until Setup has run. Features whose offsets didn't resolve are omitted.</summary>
    public static List<TrainerEntry> Generate(TrainerOffsets o)
    {
        var entries = new List<TrainerEntry>
        {
            new(SetupDescription, BuildSetup(o)),
        };

        if (o.PawnToCmc >= 0 && o.WalkSpeedOff >= 0)
            entries.Add(new("UE5 Trainer: Move Speed x3", BuildKnob("speed", o.WalkSpeedOff, "3.0")));
        if (o.PawnToCmc >= 0 && o.GravityOff >= 0)
            entries.Add(new("UE5 Trainer: Low Gravity x0.25", BuildKnob("grav", o.GravityOff, "0.25")));
        if (o.PawnToCmc >= 0 && o.JumpOff >= 0)
            entries.Add(new("UE5 Trainer: Super Jump (4x height)", BuildJump(o.JumpOff, "4.0")));
        if (o.GodBits.Count > 0)
            entries.Add(new("UE5 Trainer: God Mode", BuildGodMode()));
        // Pure-Lua velocity fly (no DLL, no ProcessEvent) — needs the CMC MovementMode
        // + Velocity offsets and a Controller back-ref for the view-relative basis.
        // One entry per key preset (WASD often collides with the game's own movement).
        if (o.PawnToCmc >= 0 && o.MoveModeOff >= 0 && o.VelocityOff >= 0
            && o.CtrlRotOff >= 0 && o.PawnToController >= 0)
            for (int p = 0; p < FlyKeyPresets.Length; p++)
                entries.Add(new($"UE5 Trainer: Fly ({FlyKeyPresets[p].Name}, view-relative)",
                                BuildFly(p, FlyKeyPresets[p])));

        // Coordinate teleport (Save/Recall) — IsUsable already guarantees these.
        entries.Add(new(SaveDescription, BuildTpSave()));
        entries.Add(new(RecallDescription, BuildTpRecall()));

        return entries;
    }

    // ---- Setup: AOB-scan GWorld, bake config, define shared globals ----
    private static string BuildSetup(TrainerOffsets o)
    {
        var sb = new StringBuilder(4096);
        BeginEnable(sb);
        Line(sb, "-- ============================================================");
        Line(sb, "-- UE5 Standalone Trainer (no DLL) -- baked for ONE game+version");
        Line(sb, "-- Offsets go stale if the game is patched -- regenerate from UE5CEDumper.");
        Line(sb, "-- ============================================================");

        // [TRAINER-SETUP-AGAIN-2026-12-29] UE5T and its timers live in CE's Lua state, which outlasts the game's process and
        // the table: replaced as they are, the timers would write on with nothing left that can stop them.
        Line(sb, "-- End what an earlier Setup started: Cheat Engine keeps it when the game restarts or a table is opened.");
        AppendTurnEverythingOff(sb);
        Line(sb);
        // Config table (baked)
        Line(sb, "UE5T = {");
        Line(sb, "  pid = getOpenedProcessID(),   -- every address below is this process's");
        Line(sb, $"  module = {LuaModule(o.Module)},");
        Line(sb, $"  aob = '{o.GWorldAob}', pos = {o.GWorldAobPos}, aoblen = {o.GWorldAobLen},");
        Line(sb, "  sym = 'ue5t_gworld',");
        Line(sb, "  toPawn = {");
        foreach (var h in o.Chain)
            Line(sb, $"    {{ off = {Hex(h.Offset)}, deref = {(h.Deref ? "true" : "false")} }},   -- {h.Field}");
        Line(sb, "  },");
        Line(sb, $"  rootOff = {Hex(o.PawnToRoot)}, relLocOff = {Hex(o.RootToRelLoc)}, vecWidth = {o.VecElementWidth},");
        Line(sb, $"  cmcOff = {Hex(o.PawnToCmc)}, maxWalkOff = {Hex(o.WalkSpeedOff)}, gravOff = {Hex(o.GravityOff)}, jumpOff = {Hex(o.JumpOff)},");
        // Fly config: MovementMode / Velocity on the CMC, ControlRotation via the
        // Controller back-ref (yaw = ControlRotation's 2nd component = +vecWidth).
        Line(sb, $"  moveModeOff = {Hex(o.MoveModeOff)}, velOff = {Hex(o.VelocityOff)}, ctrlRotOff = {Hex(o.CtrlRotOff)}, controllerOff = {Hex(o.PawnToController)},");
        Line(sb, "  flySpeed = 1200, flyTickMs = 16,   -- fly: edit flySpeed (uu/s)");
        Line(sb, "  godBits = {");
        foreach (var b in o.GodBits)
            Line(sb, $"    {{ off = {Hex(b.ByteOffset)}, mask = {Hex(b.Mask)}, protect = {b.Protect} }},   -- {b.Name}");
        Line(sb, "  },");
        Line(sb, "  tickMs = 50,");
        Line(sb, "  rows = {},   -- this row and the feature rows ticked since, by record ID");
        Line(sb, "}");
        Line(sb);

        foreach (var line in CeLuaHygiene.ModuleScanLua) Line(sb, line);
        Line(sb);

        Line(sb, "if UE5T.aob == '' or #UE5T.toPawn == 0 then");
        Line(sb, "  showMessage('[UE5 Trainer] Config missing (no AOB / chain). Regenerate from UE5CEDumper.')");
        Line(sb, CeLuaHygiene.DeferredUntickLua("  "));
        Line(sb, "  return");
        Line(sb, "end");
        // [PATH-CE-MODULE-VIEW] Scan CE's OWN name for the main module (CeLuaHygiene.MainModuleNameLua, the ANSI bytes
        // enumModules reports); the baked UE5T.module is the Unicode name, which CE does not know for a non-ASCII exe
        // (ゲーム-… is ???-… to CE on code page 950). UE5T.module stays in the table as information only.
        Line(sb, "local mod = " + CeLuaHygiene.MainModuleNameLua);
        Line(sb, "if mod == nil or mod == '' then");
        Line(sb, "  showMessage('[UE5 Trainer] No process is opened in Cheat Engine. Attach CE to the game, then tick Setup again.')");
        Line(sb, CeLuaHygiene.DeferredUntickLua("  "));
        Line(sb, "  return");
        Line(sb, "end");
        Line(sb, "local hit = ue5_scan_module(mod, UE5T.aob)");
        Line(sb, "if not hit then");
        Line(sb, "  showMessage('[UE5 Trainer] GWorld AOB scan FAILED in '..tostring(ansiToUTF8(mod) or mod)..'. Baked for one game+version; aborting (no fallback).')");
        Line(sb, CeLuaHygiene.DeferredUntickLua("  "));
        Line(sb, "  return");
        Line(sb, "end");
        Line(sb, "local hitv = tonumber(hit, 16)");
        Line(sb, "local disp = readInteger(hitv + UE5T.pos, true)");
        Line(sb, "if not disp then");
        Line(sb, "  showMessage('[UE5 Trainer] Could not read RIP displacement. Aborting.')");
        Line(sb, CeLuaHygiene.DeferredUntickLua("  "));
        Line(sb, "  return");
        Line(sb, "end");
        Line(sb, "local gworldSlot = disp + hitv + UE5T.aoblen");
        Line(sb, "synchronize(function()");
        Line(sb, "  unregisterSymbol(UE5T.sym)");
        Line(sb, "  " + CeLuaHygiene.RegisterSessionSymbol("UE5T.sym", "gworldSlot"));
        Line(sb, "end)");
        Line(sb, "dbg(string.format('[UE5 Trainer] gworld slot = %X', gworldSlot))");
        Line(sb);

        // Shared globals (re-walk + read/write + freeze helpers)
        AppendGlobals(sb);

        Line(sb, "UE5T_ready = true");
        AppendRowIsOn(sb);   // a second Setup takes over from this one, and unticks it
        Line(sb, "dbg('[UE5 Trainer] setup OK')");
        Line(sb, $"if DEBUG == 0 then {Close} end");
        EndEnable(sb);

        // DISABLE: stop everything + drop the symbol
        BeginDisable(sb);
        AppendRowIsOff(sb);
        AppendTurnEverythingOff(sb);
        Line(sb, "if UE5T then synchronize(function() unregisterSymbol(UE5T.sym) end) end");
        Line(sb, $"if DEBUG == 0 then {Close} end");
        EndDisable(sb);
        return sb.ToString();
    }

    /// <summary>Stops every timer and puts back what each one held. God Mode and Fly are undone here and not left to their
    /// own records: those need the symbol and the preset tag. Only when the timer ran -- otherwise the values are the
    /// game's own. In another process nothing is written: <c>UE5T_pawn</c> answers nil there. The state can be an older
    /// version's trainer, so what that one may not have is asked for first.</summary>
    private static void AppendTurnEverythingOff(StringBuilder sb)
    {
        Line(sb, "if UE5T then");
        Line(sb, "  if UE5T_stopKnob then UE5T_stopKnob('speed'); UE5T_stopKnob('grav'); UE5T_stopKnob('jump') end");
        Line(sb, "  local t = UE5T.god_timer");
        Line(sb, "  if t then");
        Line(sb, "    t.destroy(); UE5T.god_timer = nil");
        Line(sb, "    if UE5T_restoreGod then UE5T_restoreGod() end");
        Line(sb, "  end");
        Line(sb, "  local ft = UE5T.fly_timer");
        Line(sb, "  if ft then");
        Line(sb, "    ft.destroy(); UE5T.fly_timer = nil");
        Line(sb, "    if UE5T_restoreFly then UE5T_restoreFly() end");
        Line(sb, "  end");
        Line(sb, "  UE5T.fly_preset = nil");
        // [TRAINER-SETUP-UNTICK-2026-12-29] Their own [DISABLE] has nothing left to undo, so it is not run.
        // An ID can be another record's by now: CE gives a new one the ID after the highest.
        Line(sb, "  -- The rows whose cheats just went off: none may go on showing as on.");
        Line(sb, "  for id in pairs(UE5T.rows or {}) do");
        Line(sb, "    local mr = getAddressList().getMemoryRecordByID(id)");
        Line(sb, "    if mr and mr.Active and (mr.Script or ''):find('UE5T', 1, true) then mr.disableWithoutExecute() end");
        Line(sb, "  end");
        Line(sb, "  UE5T.rows = {}");
        Line(sb, "end");
        Line(sb, "UE5T_ready = false");
    }

    /// <summary>The row is on: Setup, when it is unticked or ticked again, turns it off and unticks it.</summary>
    private static void AppendRowIsOn(StringBuilder sb) =>
        Line(sb, "if memrec then UE5T.rows[memrec.ID] = true end");

    private static void AppendRowIsOff(StringBuilder sb) =>
        Line(sb, "if memrec and UE5T and UE5T.rows then UE5T.rows[memrec.ID] = nil end");

    /// <summary>What Setup left lives on in Cheat Engine after the game restarts, for a game that is not there.</summary>
    private const string SetupIsNotOn = "if not UE5T_ready or UE5T.pid ~= getOpenedProcessID() then";

    private static void AppendGlobals(StringBuilder sb)
    {
        Line(sb, "function UE5T_pawn()");
        Line(sb, "  if UE5T.pid ~= getOpenedProcessID() then return nil end   -- another game, or this one restarted: tick Setup again");
        Line(sb, "  local addr = readQword(UE5T.sym)   -- *(gworld slot) = UWorld*");
        Line(sb, "  if not addr or addr == 0 then return nil end");
        Line(sb, "  for _, h in ipairs(UE5T.toPawn) do");
        Line(sb, "    if h.deref then addr = readQword(addr + h.off) else addr = addr + h.off end");
        Line(sb, "    if not addr or addr == 0 then return nil end");
        Line(sb, "  end");
        Line(sb, "  return addr");
        Line(sb, "end");
        Line(sb, "function UE5T_deref(base, off)");
        Line(sb, "  local a = readQword(base + off)");
        Line(sb, "  if not a or a == 0 then return nil end");
        Line(sb, "  return a");
        Line(sb, "end");
        Line(sb, "function UE5T_rdv(a)");
        Line(sb, "  if UE5T.vecWidth == 8 then return readDouble(a) else return readFloat(a) end");
        Line(sb, "end");
        Line(sb, "function UE5T_wrv(a, v)");
        Line(sb, "  if UE5T.vecWidth == 8 then writeDouble(a, v) else writeFloat(a, v) end");
        Line(sb, "end");
        // Single-bit set/clear via pure arithmetic (mask is a power of two): no bitwise
        // helper (CE's bAnd/bOr) and no bitwise operator, so it runs on any Lua CE embeds.
        Line(sb, "function UE5T_setbit(a, mask, want)");
        Line(sb, "  local b = readByte(a)");
        Line(sb, "  if not b then return end");
        Line(sb, "  local isSet = math.floor(b / mask) % 2");
        Line(sb, "  if want == 1 and isSet == 0 then writeByte(a, b + mask)");
        Line(sb, "  elseif want == 0 and isSet == 1 then writeByte(a, b - mask) end");
        Line(sb, "end");
        Line(sb, "function UE5T_restoreGod()   -- every protection bit back to unprotected");
        Line(sb, "  local p = UE5T_pawn()");
        Line(sb, "  if p then for _, g in ipairs(UE5T.godBits) do UE5T_setbit(p + g.off, g.mask, 1 - g.protect) end end");
        Line(sb, "end");
        Line(sb, "function UE5T_restoreFly()   -- the captured MovementMode, and standing still");
        Line(sb, "  if UE5T_ready and UE5T.fly_pawn then");
        Line(sb, "    local p = UE5T_pawn()");
        Line(sb, "    local c = p and UE5T_deref(p, UE5T.cmcOff)");
        Line(sb, "    if c then");
        Line(sb, "      writeByte(c + UE5T.moveModeOff, UE5T.fly_baseMode or 1)");
        Line(sb, "      UE5T_wrv(c + UE5T.velOff, 0)");
        Line(sb, "      UE5T_wrv(c + UE5T.velOff + UE5T.vecWidth, 0)");
        Line(sb, "      UE5T_wrv(c + UE5T.velOff + 2 * UE5T.vecWidth, 0)");
        Line(sb, "    end");
        Line(sb, "  end");
        Line(sb, "  UE5T.fly_pawn = nil");
        Line(sb, "end");
        Line(sb, "function UE5T_stopKnob(key)");
        Line(sb, "  local t = UE5T[key..'_timer']");
        Line(sb, "  if t then t.destroy(); UE5T[key..'_timer'] = nil end");
        Line(sb, "  -- restore the captured natural base so DISABLE reverts the value");
        Line(sb, "  -- (and a later re-enable re-captures the natural base, not a forced one)");
        Line(sb, "  local base = UE5T[key..'_base']");
        Line(sb, "  local off = UE5T[key..'_off']");
        Line(sb, "  if base and off then");
        Line(sb, "    local p = UE5T_pawn()");
        Line(sb, "    local c = p and UE5T_deref(p, UE5T.cmcOff)");
        Line(sb, "    if c then writeFloat(c + off, base) end");
        Line(sb, "  end");
        Line(sb, "  UE5T[key..'_pawn'] = nil");
        Line(sb, "  UE5T[key..'_base'] = nil");
        Line(sb, "  UE5T[key..'_off'] = nil");
        Line(sb, "end");
        Line(sb, "function UE5T_startKnob(key, off, mult)");
        Line(sb, "  UE5T_stopKnob(key)");
        Line(sb, "  UE5T[key..'_off'] = off   -- remembered so UE5T_stopKnob can restore");
        Line(sb, "  local t = createTimer(nil, false)");
        Line(sb, "  t.Interval = UE5T.tickMs");
        Line(sb, "  t.OnTimer = function()");
        Line(sb, "    local p = UE5T_pawn(); if not p then return end");
        Line(sb, "    local c = UE5T_deref(p, UE5T.cmcOff); if not c then return end");
        Line(sb, "    local a = c + off");
        Line(sb, "    if UE5T[key..'_pawn'] ~= p then");
        Line(sb, "      UE5T[key..'_base'] = readFloat(a)   -- (re)capture natural base on (re)spawn");
        Line(sb, "      UE5T[key..'_pawn'] = p");
        Line(sb, "    end");
        Line(sb, "    local base = UE5T[key..'_base']");
        Line(sb, "    if base then writeFloat(a, base * mult) end");
        Line(sb, "  end");
        Line(sb, "  t.Enabled = true");
        Line(sb, "  UE5T[key..'_timer'] = t");
        Line(sb, "end");
    }

    // ---- Movement knob (Move Speed / Low Gravity) ----
    private static string BuildKnob(string key, int off, string mult)
    {
        var sb = new StringBuilder(1024);
        BeginEnable(sb);
        Line(sb, SetupIsNotOn);
        Line(sb, "  showMessage('[UE5 Trainer] Enable Setup first.')");
        Line(sb, CeLuaHygiene.DeferredUntickLua("  "));
        Line(sb, "  return");
        Line(sb, "end");
        Line(sb, $"UE5T_startKnob('{key}', {Hex(off)}, {mult})");
        AppendRowIsOn(sb);
        Line(sb, $"if DEBUG == 0 then {Close} end");
        EndEnable(sb);
        BeginDisable(sb);
        AppendRowIsOff(sb);
        Line(sb, $"if UE5T_stopKnob then UE5T_stopKnob('{key}') end");
        Line(sb, $"if DEBUG == 0 then {Close} end");
        EndDisable(sb);
        return sb.ToString();
    }

    // ---- Super Jump: JumpZVelocity scales with sqrt(height) ----
    private static string BuildJump(int off, string height)
    {
        var sb = new StringBuilder(1024);
        BeginEnable(sb);
        Line(sb, SetupIsNotOn);
        Line(sb, "  showMessage('[UE5 Trainer] Enable Setup first.')");
        Line(sb, CeLuaHygiene.DeferredUntickLua("  "));
        Line(sb, "  return");
        Line(sb, "end");
        Line(sb, $"local HEIGHT = {height}            -- edit: jump-height multiplier");
        Line(sb, "local MULT = math.sqrt(HEIGHT)   -- velocity scales with sqrt(height)");
        Line(sb, $"UE5T_startKnob('jump', {Hex(off)}, MULT)");
        AppendRowIsOn(sb);
        Line(sb, $"if DEBUG == 0 then {Close} end");
        EndEnable(sb);
        BeginDisable(sb);
        AppendRowIsOff(sb);
        Line(sb, "if UE5T_stopKnob then UE5T_stopKnob('jump') end");
        Line(sb, $"if DEBUG == 0 then {Close} end");
        EndDisable(sb);
        return sb.ToString();
    }

    // ---- God Mode: freeze every matched protection bit ----
    private static string BuildGodMode()
    {
        var sb = new StringBuilder(1024);
        BeginEnable(sb);
        Line(sb, SetupIsNotOn);
        Line(sb, "  showMessage('[UE5 Trainer] Enable Setup first.')");
        Line(sb, CeLuaHygiene.DeferredUntickLua("  "));
        Line(sb, "  return");
        Line(sb, "end");
        Line(sb, "if #UE5T.godBits == 0 then");
        Line(sb, "  showMessage('[UE5 Trainer] No protection bit was resolved.')");
        Line(sb, CeLuaHygiene.DeferredUntickLua("  "));
        Line(sb, "  return");
        Line(sb, "end");
        Line(sb, "local old = UE5T.god_timer");
        Line(sb, "if old then old.destroy(); UE5T.god_timer = nil end");
        Line(sb, "local t = createTimer(nil, false)");
        Line(sb, "t.Interval = UE5T.tickMs");
        Line(sb, "t.OnTimer = function()");
        Line(sb, "  local p = UE5T_pawn(); if not p then return end");
        Line(sb, "  for _, g in ipairs(UE5T.godBits) do UE5T_setbit(p + g.off, g.mask, g.protect) end");
        Line(sb, "end");
        Line(sb, "t.Enabled = true");
        Line(sb, "UE5T.god_timer = t");
        AppendRowIsOn(sb);
        Line(sb, "dbg('[UE5 Trainer] GodMode ON')");
        Line(sb, $"if DEBUG == 0 then {Close} end");
        EndEnable(sb);
        BeginDisable(sb);
        AppendRowIsOff(sb);
        Line(sb, "local t = UE5T and UE5T.god_timer");
        Line(sb, "if t then t.destroy(); UE5T.god_timer = nil end");
        Line(sb, "if UE5T_ready then UE5T_restoreGod() end");
        Line(sb, $"if DEBUG == 0 then {Close} end");
        EndDisable(sb);
        return sb.ToString();
    }

    // ---- Fly: pure-Lua velocity-drive, view-relative (no DLL, no ProcessEvent) ----
    // Holds MOVE_Flying(5) on the CMC and drives its Velocity each ~60 Hz tick from a
    // key preset, projected onto the camera (ControlRotation) yaw. Turn with the
    // mouse. No Noclip here — that needs SetActorEnableCollision (a ProcessEvent
    // invoke the standalone path avoids). Best-effort: a game that overwrites Velocity
    // every frame (e.g. FF7 Rebirth) won't move — use the DLL Fly instead.
    //
    // The presets share ONE timer + an owner tag (UE5T.fly_preset). Enabling a
    // preset takes ownership (destroys any other's timer); disabling only tears down
    // if it still owns it — so switching presets is clean and unticking the losing
    // preset's stale checkbox doesn't kill the active one.
    private readonly record struct FlyKeys(string Name, int Fwd, int Back, int Left, int Right, int Up, int Down);
    private static readonly FlyKeys[] FlyKeyPresets =
    {
        new("WASD",   0x57, 0x53, 0x41, 0x44, 0x5A, 0x43),   // W S A D  Z(up) C(down)
        new("Numpad", 0x68, 0x62, 0x64, 0x66, 0x61, 0x63),   // 8 2 4 6  1(up) 3(down)
        new("Arrows", 0x26, 0x28, 0x25, 0x27, 0x21, 0x22),   // Up Dn Lt Rt  PgUp PgDn
    };

    private static string BuildFly(int idx, FlyKeys k)
    {
        var sb = new StringBuilder(2048);
        BeginEnable(sb);
        Line(sb, SetupIsNotOn);
        Line(sb, "  showMessage('[UE5 Trainer] Enable Setup first.')");
        Line(sb, CeLuaHygiene.DeferredUntickLua("  "));
        Line(sb, "  return");
        Line(sb, "end");
        Line(sb, "if not isKeyPressed then");
        Line(sb, "  showMessage('[UE5 Trainer] Fly needs CE isKeyPressed -- update Cheat Engine.')");
        Line(sb, CeLuaHygiene.DeferredUntickLua("  "));
        Line(sb, "  return");
        Line(sb, "end");
        Line(sb, "local old = UE5T.fly_timer");
        // Restored first when another preset was flying: the capture below would take its MOVE_Flying for the natural mode.
        Line(sb, "if old then old.destroy(); UE5T.fly_timer = nil; UE5T_restoreFly() end");
        Line(sb, $"UE5T.fly_preset = {idx}   -- this preset now owns the shared fly timer");
        Line(sb, "UE5T.fly_pawn = nil   -- re-capture the natural MovementMode on (re)enable");
        Line(sb, "local t = createTimer(nil, false)");
        Line(sb, "t.Interval = UE5T.flyTickMs");
        Line(sb, "t.OnTimer = function()");
        Line(sb, "  local p = UE5T_pawn(); if not p then return end");
        Line(sb, "  local c = UE5T_deref(p, UE5T.cmcOff); if not c then return end");
        Line(sb, "  -- capture the pawn's natural MovementMode once, then force MOVE_Flying(5)");
        Line(sb, "  if UE5T.fly_pawn ~= p then UE5T.fly_baseMode = readByte(c + UE5T.moveModeOff) or 1; UE5T.fly_pawn = p end");
        Line(sb, "  writeByte(c + UE5T.moveModeOff, 5)");
        Line(sb, "  local vx, vy, vz = 0, 0, 0");
        Line(sb, "  -- Only drive movement while the GAME is the foreground process, so the");
        Line(sb, "  -- keys don't fly the character while you're typing in CE / elsewhere.");
        Line(sb, "  -- Otherwise velocity stays 0 = hover in place (still flying).");
        Line(sb, "  if getForegroundProcess() == getOpenedProcessID() then");
        Line(sb, "    -- view-relative basis: yaw = ControlRotation (2nd component) on the Controller");
        Line(sb, "    local yaw = 0");
        Line(sb, "    local ctrl = UE5T_deref(p, UE5T.controllerOff)");
        Line(sb, "    if ctrl then yaw = UE5T_rdv(ctrl + UE5T.ctrlRotOff + UE5T.vecWidth) or 0 end");
        Line(sb, "    local r = math.rad(yaw)");
        Line(sb, "    local fx, fy = math.cos(r), math.sin(r)     -- forward (yaw)");
        Line(sb, "    local rx, ry = -math.sin(r), math.cos(r)    -- right");
        Line(sb, $"    if isKeyPressed({Hex(k.Fwd)}) then vx = vx + fx; vy = vy + fy end   -- forward");
        Line(sb, $"    if isKeyPressed({Hex(k.Back)}) then vx = vx - fx; vy = vy - fy end   -- back");
        Line(sb, $"    if isKeyPressed({Hex(k.Right)}) then vx = vx + rx; vy = vy + ry end   -- right");
        Line(sb, $"    if isKeyPressed({Hex(k.Left)}) then vx = vx - rx; vy = vy - ry end   -- left");
        Line(sb, $"    if isKeyPressed({Hex(k.Up)}) then vz = vz + 1 end                    -- up");
        Line(sb, $"    if isKeyPressed({Hex(k.Down)}) then vz = vz - 1 end                    -- down");
        Line(sb, "    local len = math.sqrt(vx*vx + vy*vy + vz*vz)");
        Line(sb, "    if len > 0.0001 then local s = UE5T.flySpeed / len; vx = vx*s; vy = vy*s; vz = vz*s end");
        Line(sb, "  end");
        Line(sb, "  UE5T_wrv(c + UE5T.velOff, vx)");
        Line(sb, "  UE5T_wrv(c + UE5T.velOff + UE5T.vecWidth, vy)");
        Line(sb, "  UE5T_wrv(c + UE5T.velOff + 2 * UE5T.vecWidth, vz)");
        Line(sb, "end");
        Line(sb, "t.Enabled = true");
        Line(sb, "UE5T.fly_timer = t");
        AppendRowIsOn(sb);
        Line(sb, $"dbg('[UE5 Trainer] Fly ON ({k.Name}, turn with mouse)')");
        Line(sb, $"if DEBUG == 0 then {Close} end");
        EndEnable(sb);
        BeginDisable(sb);
        AppendRowIsOff(sb);
        Line(sb, $"if UE5T and UE5T.fly_preset == {idx} then   -- only tear down if we still own it");
        Line(sb, "  local t = UE5T.fly_timer");
        Line(sb, "  if t then t.destroy(); UE5T.fly_timer = nil end");
        Line(sb, "  UE5T.fly_preset = nil");
        Line(sb, "  UE5T_restoreFly()");
        Line(sb, "end");
        Line(sb, $"if DEBUG == 0 then {Close} end");
        EndDisable(sb);
        return sb.ToString();
    }

    // ---- Coordinate TP: Save current RelativeLocation ----
    private static string BuildTpSave()
    {
        var sb = new StringBuilder(1024);
        BeginEnable(sb);
        AppendTpWeakNote(sb);
        // [INVOKE-SAMPLE-UNTICK-BEFORE-MODAL] Every path falls through to ONE message and then the untick: armed above a
        // showMessage, the timer fires inside the modal, before CE has ticked the row, and the untick does nothing.
        Line(sb, "local msg");
        Line(sb, SetupIsNotOn);
        Line(sb, "  msg = '[UE5 Trainer] Enable Setup first.'");
        Line(sb, "else");
        Line(sb, "  local p = UE5T_pawn()");
        Line(sb, "  local rc = p and UE5T_deref(p, UE5T.rootOff)");
        Line(sb, "  if rc then");
        Line(sb, "    local a = rc + UE5T.relLocOff");
        Line(sb, "    UE5T.savedX = UE5T_rdv(a)");
        Line(sb, "    UE5T.savedY = UE5T_rdv(a + UE5T.vecWidth)");
        Line(sb, "    UE5T.savedZ = UE5T_rdv(a + 2 * UE5T.vecWidth)");
        Line(sb, "    dbg('[UE5 Trainer] saved position')");
        Line(sb, "  else");
        Line(sb, "    msg = '[UE5 Trainer] Could not resolve pawn/RootComponent to save.'");
        Line(sb, "  end");
        Line(sb, "end");
        Line(sb, "if msg then showMessage(msg) end");
        AppendUntick(sb, SaveDescription);
        Line(sb, $"if DEBUG == 0 and not msg then {Close} end");
        EndEnable(sb);
        BeginDisable(sb);
        Line(sb, $"if DEBUG == 0 then {Close} end");
        EndDisable(sb);
        return sb.ToString();
    }

    // ---- Coordinate TP: Recall saved RelativeLocation ----
    private static string BuildTpRecall()
    {
        var sb = new StringBuilder(1024);
        BeginEnable(sb);
        AppendTpWeakNote(sb);
        // [INVOKE-SAMPLE-UNTICK-BEFORE-MODAL] One message, then the untick -- see BuildTpSave.
        Line(sb, "local msg");
        Line(sb, SetupIsNotOn);
        Line(sb, "  msg = '[UE5 Trainer] Enable Setup first.'");
        Line(sb, "elseif not UE5T.savedX then");
        Line(sb, "  msg = '[UE5 Trainer] No saved position -- run TP Save first.'");
        Line(sb, "else");
        Line(sb, "  local p = UE5T_pawn()");
        Line(sb, "  local rc = p and UE5T_deref(p, UE5T.rootOff)");
        Line(sb, "  if rc then");
        Line(sb, "    local a = rc + UE5T.relLocOff");
        Line(sb, "    UE5T_wrv(a, UE5T.savedX)");
        Line(sb, "    UE5T_wrv(a + UE5T.vecWidth, UE5T.savedY)");
        Line(sb, "    UE5T_wrv(a + 2 * UE5T.vecWidth, UE5T.savedZ)");
        Line(sb, "    dbg('[UE5 Trainer] recalled')");
        Line(sb, "  else");
        Line(sb, "    msg = '[UE5 Trainer] Could not resolve pawn/RootComponent to recall.'");
        Line(sb, "  end");
        Line(sb, "end");
        Line(sb, "if msg then showMessage(msg) end");
        AppendUntick(sb, RecallDescription);
        Line(sb, $"if DEBUG == 0 and not msg then {Close} end");
        EndEnable(sb);
        BeginDisable(sb);
        Line(sb, $"if DEBUG == 0 then {Close} end");
        EndDisable(sb);
        return sb.ToString();
    }

    // ---- shared emit helpers ----

    private static void BeginEnable(StringBuilder sb)
    {
        Line(sb, "[ENABLE]");
        Line(sb, "{$lua}");
        Line(sb, "if syntaxcheck then return end");
        CeLuaHygiene.AppendDebugPreamble(sb);
        CeLuaHygiene.AppendAttribution(sb);
    }

    // Coordinate TP here is a RAW memory write (no DLL) — call out that it's the
    // weaker path so users understand a non-moving character isn't a bug.
    private static void AppendTpWeakNote(StringBuilder sb)
    {
        Line(sb, "-- NOTE: this coordinate teleport is a RAW memory write (no DLL) and is");
        Line(sb, "-- WEAKER than the in-app Teleport tab: on games that don't refresh the");
        Line(sb, "-- cached world transform from RelativeLocation, the coords change but the");
        Line(sb, "-- character may not visibly move. The DLL path calls the engine's own");
        Line(sb, "-- teleport functions (ProcessEvent) and is more reliable.");
    }

    private static void EndEnable(StringBuilder sb)
    {
        Line(sb, "{$asm}");
        Line(sb);
    }

    private static void BeginDisable(StringBuilder sb)
    {
        Line(sb, "[DISABLE]");
        Line(sb, "{$lua}");
        Line(sb, "if syntaxcheck then return end");
        CeLuaHygiene.AppendDebugPreamble(sb);
    }

    private static void EndDisable(StringBuilder sb) => Line(sb, "{$asm}");

    // Momentary: after the action runs, untick this entry ~50ms later (fires once).
    //
    // ⚠ TWO untick shapes live in this file and they are not interchangeable.
    // [TRAINERUNTICK-2026-08-21]
    //
    // THIS one is for the momentary TP rows. Every path of a TP row falls through to it, after the
    // row's one message, so the timer exists whichever way the row went — success or "Enable Setup
    // first" alike. Not above the messages: showMessage is modal and pumps the timer while the block
    // still runs, before CE has ticked the row, and the untick then does nothing
    // [INVOKE-SAMPLE-UNTICK-BEFORE-MODAL]. It looks the record up by DESCRIPTION at fire time rather
    // than capturing `memrec`.
    //
    // The stateful toggles use
    // CeLuaHygiene.DeferredUntickLua() at each bail-out instead: they must STAY ticked while the
    // cheat is on, so they can only untick on the paths that applied nothing.
    //
    // ⚠ A `memrec` grep is NOT a way to audit this file: this helper unticks without ever
    // naming `memrec`, so the grep misses it.
    private static void AppendUntick(StringBuilder sb, string desc)
    {
        Line(sb, "createTimer(50, function()");
        Line(sb, $"  local mr = getAddressList().getMemoryRecordByDescription('{CeLuaHygiene.EscapeLuaString(desc)}')");
        Line(sb, "  if mr then mr.Active = false end");
        Line(sb, "end)");
    }

    private static string LuaModule(string? module) =>
        // [PATH-TRAINER-APOSTROPHE] Escaped like every other name-derived literal: unescaped, an apostrophe in the
        // exe name (Tony's-Win64-Shipping.exe) is a Lua syntax error and Setup never enables.
        string.IsNullOrWhiteSpace(module) ? "nil" : $"'{CeLuaHygiene.EscapeLuaString(module)}'";

    private static string Hex(int v) =>
        v < 0 ? "-1" : "0x" + v.ToString("X", CultureInfo.InvariantCulture);

    private static void Line(StringBuilder sb, string text = "")
    {
        sb.Append(text);
        sb.Append('\n');   // LF-only for CE compatibility
    }
}
