using System.Text;
using UE5DumpUI.Core;

namespace UE5DumpUI.Services;

/// <summary>
/// Generates the bootstrap AA Script that injects <c>UE5Dumper.dll</c> and waits
/// for it to come up — the same job as the <c>[ENABLE]</c> block of the
/// standalone <c>scripts/UE5CEDumper.CT</c>, but as a memory record that can be
/// pushed into the table the user ALREADY has open (via the AOBMaker plugin's
/// <c>CreateAAScript</c>, or pasted as CE record XML).
///
/// <para><b>Why this exists.</b> Cheat Engine holds one table at a time, so the
/// standalone <c>.CT</c> forces a two-stage load: open ours to inject, then open
/// the game's own table — at which point the injection entry is gone. Pushing the
/// same logic into the user's table removes that entirely. The standalone
/// <c>.CT</c> stays shipped and supported as the developer / no-AOBMaker path.</para>
///
/// <para><b>Readiness, not a fixed sleep.</b> <c>[ENABLE]</c> polls the DLL's
/// <c>initState</c> in the Mimic mailbox (<see cref="CeMailboxLayout.OffInitState"/>)
/// every <see cref="CeReadinessLua.PollIntervalMs"/> ms. That is a pure memory read through the
/// exported <c>g_invokeMailbox</c> symbol — deliberately NOT <c>executeCodeEx</c>,
/// which needs <c>CreateRemoteThread</c> and is exactly what games block during
/// start-up. A timeout is an ERROR (the window stays open), never a silent
/// "probably fine".</para>
///
/// <para><b>Symbol resolution runs inside the poll loop</b>, not once up-front:
/// CE's symbol handler may not have picked up the just-injected module yet, and a
/// single failed <c>getAddress</c> would otherwise abort a perfectly healthy
/// start-up.</para>
///
/// <para><c>[DISABLE]</c> shuts the DLL down via <c>executeCodeEx</c>, which is
/// safe there: by then the game is running normally, so remote threads work.</para>
/// </summary>
public static class CeInjectScriptGenerator
{
    /// <summary>Description used for the CE address-list record.</summary>
    public const string RecordDescription = "UE5CEDumper: Inject DLL + Start Pipe Server";

    /// <summary>Group folder the record is nested under in CE's address list, so a
    /// pushed bootstrap doesn't litter the user's own table root.</summary>
    public const string RecordGroup = "UE5CEDumper (DLL)";

    /// <summary>Description of the inert reminder row pushed beside the bootstrap record.
    /// Short enough to read in CE's list without widening the column; the detail lives in
    /// the script, which shows it if the row is ticked.</summary>
    public const string ReminderDescription =
        "* Click back into the GAME window before ticking these -- commands run on the game thread";

    /// <summary>
    /// An inert row whose only job is to be READ. Every mailbox command in this table is
    /// dispatched on the game thread, so while the game is paused, alt-tabbed or sitting on
    /// a breakpoint nothing runs and the script eventually times out. That is invisible from
    /// inside Cheat Engine.
    ///
    /// <para>Two things this warns about, and the second is the one that surprises people:
    /// a timed-out command is NOT cancelled. The DLL still holds it and runs it as soon as
    /// the game ticks again, even after the script has given up on it. Clicking again after
    /// a timeout therefore QUEUES a second one.</para>
    ///
    /// <para>It applies itself to nothing, so per the table-wide rule it unticks itself
    /// rather than sitting ticked and claiming to be active.</para>
    /// </summary>
    public static string GenerateReminder()
    {
        var sb = new StringBuilder(1024);
        Line(sb, "[ENABLE]");
        Line(sb, "{$lua}");
        Line(sb, "if syntaxcheck then return end");
        Line(sb, $"-- {CeLuaHygiene.Attribution}");
        // Paragraph breaks come from string.char(10), not from a "\n" escape. The escape
        // has to survive C# source -> emitted Lua -> CE's XML-encoded <AssemblerScript>,
        // and it is the kind of thing that silently arrives as a literal backslash-n in
        // the dialog. string.char(10) has no escaping to lose.
        Line(sb, "local NL = string.char(10)");
        Line(sb, "showMessage(");
        Line(sb, "  'Mailbox commands are dispatched on the GAME THREAD.' .. NL .. NL ..");
        Line(sb, "  'While the game is paused, alt-tabbed or stopped on a breakpoint the game ' ..");
        Line(sb, "  'thread does not tick, so nothing runs and the script times out. Click back ' ..");
        Line(sb, "  'into the game window first.' .. NL .. NL ..");
        Line(sb, "  'A timed-out command is NOT cancelled: the DLL still holds it and runs it as ' ..");
        Line(sb, "  'soon as the game ticks again -- one teleport landed 35 seconds late. So do ' ..");
        Line(sb, "  'NOT click again after a timeout, or you will queue a second one.' .. NL .. NL ..");
        Line(sb, "  'Memory scans and the value list are unaffected -- they read memory directly.')");
        // Applies nothing, so it must not leave the row ticked.
        Line(sb, CeLuaHygiene.DeferredUntickLua(""));
        Line(sb, "{$asm}");
        Line(sb, "[DISABLE]");
        Line(sb, "{$lua}");
        Line(sb, "if syntaxcheck then return end");
        Line(sb, "{$asm}");
        return sb.ToString();
    }

    /// <summary>
    /// Build the [ENABLE]/[DISABLE] memory-record script.
    /// </summary>
    /// <param name="dllPath">Absolute path to <c>UE5Dumper.dll</c>. Baked into the
    /// script, so — unlike the standalone <c>.CT</c> — no directory search is
    /// needed at run time: the UI already knows where its own DLL lives.</param>
    /// <param name="codePage">[PATH-CE-INJECT-ANSI] Gives the path's ANSI bytes for a non-ASCII folder (see
    /// <see cref="CeInjectPathLua"/>). Omitted = the system's.</param>
    public static string Generate(string dllPath, ISystemCodePage? codePage = null)
    {
        var sb = new StringBuilder(4096);
        EmitEnable(sb, dllPath, codePage ?? new WindowsSystemCodePage());
        EmitDisable(sb);
        return sb.ToString();
    }

    private static void EmitEnable(StringBuilder sb, string dllPath, ISystemCodePage codePage)
    {
        Line(sb, "[ENABLE]");
        Line(sb, "{$lua}");
        Line(sb, "if syntaxcheck then return end");
        CeLuaHygiene.AppendDebugPreamble(sb);
        Line(sb, "-- ================================================================");
        Line(sb, $"-- Inject UE5Dumper.dll + start the pipe server -- {CeLuaHygiene.Attribution}");
        Line(sb, "-- Tick to inject; untick to shut the DLL down again.");
        Line(sb, "-- Pushed into YOUR table, so you do not have to open the standalone");
        Line(sb, "-- UE5CEDumper.CT first (Cheat Engine holds one table at a time).");
        Line(sb, "-- After it turns green: launch UE5DumpUI.exe and click Connect.");
        Line(sb, "-- ================================================================");
        Line(sb);

        // [INJECT-CLICK-IN-WAIT] Where the wait below pumps every message, a click on this record runs its enable inside
        // the first one's wait. It must not get as far as the bail-out for a scan somebody else started: that unticks,
        // and by the time the timer fires the first run owns the pipe. The deadline keeps an error inside the wait from
        // blocking the record for good.
        Line(sb, "-- A second click while this record is still waiting for the DLL: let the first one finish.");
        Line(sb, "local clock = (type(getTickCount) == 'function') and getTickCount or function() return 0 end");
        Line(sb, "local waiting = UE5_InjectWaiting");
        Line(sb, "if waiting and memrec and waiting.id == memrec.ID and clock() < waiting.till then return end");
        Line(sb);

        // [A3-B30-STALE-FLAG] An enable runs only on an UNTICKED record, which owns nothing -- whatever the
        // global says was left by a record no longer active. CE drops records WITHOUT running [DISABLE] on a File >
        // Open and on a process switch (MainUnit.pas: disableAllWithoutExecute), and every bail-out below defers an
        // untick that runs the disable block's guard. Cleared before the first bail-out, on every branch, so a parked
        // branch's failed UE5_AutoStart cannot tear a pipe down; the success path at the bottom stays the one claim.
        Line(sb, "-- This record owns nothing until the success path below claims it. The flag is one global that");
        Line(sb, "-- outlives a File > Open and a process switch (both drop records without running their disable");
        Line(sb, "-- block), and every bail-out below unticks -- so a stale true must not survive to reach them.");
        Line(sb, "UE5_StartedByThisRecord = false");
        Line(sb);

        // ── 0. CE must be attached to a process ──
        Line(sb, "if getOpenedProcessID() == 0 then");
        Line(sb, "  showMessage('[UE5CEDumper] No game process is attached.\\n\\n' ..");
        Line(sb, "    'Attach Cheat Engine to the running game first (File > Open Process).')");
        Line(sb, CeLuaHygiene.DeferredUntickLua("  "));
        Line(sb, "  return");
        Line(sb, "end");
        Line(sb);

        CeLuaHygiene.AppendCallDllHelper(sb);
        Line(sb);

        // ── 0.5. Already loaded? Two opposite reasons, and they need opposite handling ──
        Line(sb, "-- Already present? Then it is not injected again -- but 'already present'");
        Line(sb, "-- covers two cases that must NOT be treated alike, and the mailbox's");
        Line(sb, "-- initState is what tells them apart:");
        // NB: never write the literal "[DISABLE]" in an ENABLE-block comment — the
        // tests (and CE) slice the script on that marker, so it would truncate the
        // block here.
        Line(sb, "--   * SERVING (READY/SKIPPED): a proxy DLL deployed it, or another instance");
        Line(sb, "--     owns the pipe. Not ours. Untick -- and note that the untick is NOT what");
        Line(sb, "--     protects it: the disable block refuses on UE5_StartedByThisRecord.");
        Line(sb, "--   * STARTING (RUNNING): a proxy's scan is not done yet. Not ours either:");
        Line(sb, "--     UE5_AutoStart would only join that start, and claiming it would let the");
        Line(sb, "--     untick shut its pipe down.");
        Line(sb, "--   * PARKED (anything else): this record was ticked, unticked -- which runs");
        Line(sb, "--     UE5_Shutdown and leaves initState at IDLE -- and is now being re-ticked.");
        Line(sb, "--     Revive it in place: the DLL is still mapped, so re-injecting is wrong.");
        Line(sb, "local okGet, probe = pcall(getAddress, 'UE5_Init')");
        Line(sb, "local alreadyLoaded = okGet and probe and probe ~= 0");
        Line(sb, "if alreadyLoaded then");
        Line(sb, $"  local INIT_READY, INIT_SKIPPED = {CeMailboxLayout.InitReady}, {CeMailboxLayout.InitSkipped}");
        Line(sb, $"  local INIT_RUNNING = {CeMailboxLayout.InitRunning}");
        // BOTH spellings. CE may present an export as the bare name or only as
        // "<module>.<name>", and which one resolves is not predictable from here.
        // A miss here is silent and it is NOT harmless: `pre` stays nil, a serving
        // DLL is misread as "parked", and UE5_AutoStart is fired at a pipe that is
        // already up.
        Line(sb, "  local mbNow = getAddressSafe('g_invokeMailbox')");
        Line(sb, "  if not mbNow or mbNow == 0 then mbNow = getAddressSafe('UE5Dumper.g_invokeMailbox') end");
        Line(sb, "  local pre = nil");
        Line(sb, "  if mbNow and mbNow ~= 0 then");
        Line(sb, $"    local okRead, v = pcall(readInteger, mbNow + {CeMailboxLayout.OffInitState})");
        Line(sb, "    pre = okRead and v or nil");
        Line(sb, "  end");
        Line(sb, "  if pre == INIT_READY or pre == INIT_SKIPPED then");
        Line(sb, "    dbg('[UE5CEDumper] already loaded AND serving -- not ours to manage')");
        Line(sb, "    showMessage('[UE5CEDumper] Already loaded and serving in this process.\\n\\n' ..");
        Line(sb, "      'No injection needed -- just launch UE5DumpUI.exe and click Connect.')");
        // Untick: this record did not start that pipe, so its [DISABLE] must never
        // be allowed to run UE5_Shutdown against it.
        // [A3-B30-STALE-FLAG] ...and the flag that guard reads must be FALSE here. It is one global in CE's Lua
        // state, which outlives a File > Open (CE frees the records WITHOUT running [DISABLE]), so a record from the
        // previous table can have left it true -- and this very untick would then pass the guard and tear the
        // pipe down. Cleared BEFORE the untick is deferred; it fails safe, leaving the pipe up.
        Line(sb, "    UE5_StartedByThisRecord = false   -- this record owns nothing; a reloaded table may have left it true");
        Line(sb, CeLuaHygiene.DeferredUntickLua("    "));
        Line(sb, "    return");
        Line(sb, "  end");
        Line(sb, "  if pre == INIT_RUNNING then");
        Line(sb, "    dbg('[UE5CEDumper] already loaded and still scanning -- not ours to manage')");
        Line(sb, "    showMessage('[UE5CEDumper] Already loaded in this process, and its start-up scan is still running.\\n\\n' ..");
        Line(sb, "      'No injection needed -- wait a few seconds, then launch UE5DumpUI.exe and click Connect.')");
        // The ownership flag was cleared at the top of the block, so this untick leaves the other start alone.
        Line(sb, CeLuaHygiene.DeferredUntickLua("    "));
        Line(sb, "    return");
        Line(sb, "  end");
        Line(sb, "  dbg('[UE5CEDumper] loaded but parked -- restarting via UE5_AutoStart')");
        Line(sb, "  if not callDLL('UE5_AutoStart') then");
        Line(sb, "    showMessage('[UE5CEDumper] The DLL is loaded but could not be restarted.\\n\\n' ..");
        Line(sb, "      'UE5_AutoStart did not run -- the game may be blocking remote threads.\\n' ..");
        Line(sb, "      'Restart the game to get a clean state.')");
        Line(sb, CeLuaHygiene.DeferredUntickLua("    "));
        Line(sb, "    return");
        Line(sb, "  end");
        Line(sb, "end");
        Line(sb);

        // ── 1. Inject (only when it is not already mapped) ──
        CeInjectPathLua.AppendLocals(sb, dllPath, codePage);
        Line(sb, "if not alreadyLoaded then");
        // [PATH-CE-INJECT-ANSI] Applied nothing: untick, as every bail-out here does.
        CeInjectPathLua.AppendRefusal(sb, "  ", CeLuaHygiene.DeferredUntickLua("    ") + "\n    return");
        Line(sb, "  dbg('[UE5CEDumper] injecting ' .. DLL_PATH_SHOWN)");
        Line(sb, "  if not injectDLL(DLL_PATH) then");
        Line(sb, "    showMessage('[UE5CEDumper] injectDLL failed.\\n\\n' ..");
        Line(sb, "      'Possible causes:\\n' ..");
        Line(sb, "      '  1. The DLL was moved -- expected at:\\n     ' .. DLL_PATH_SHOWN .. '\\n' ..");
        Line(sb, "      '  2. Anti-cheat is blocking injection\\n' ..");
        Line(sb, "      '  3. Cheat Engine needs to run as administrator')");
        Line(sb, CeLuaHygiene.DeferredUntickLua("    "));
        Line(sb, "    return");
        Line(sb, "  end");
        Line(sb, "end");
        Line(sb);

        // ── 2. Poll for readiness (shared emitter — see CeReadinessLua) ──
        Line(sb, $"UE5_InjectWaiting = {{ id = memrec and memrec.ID, till = clock() + {CeReadinessLua.ReadyTimeoutMs} }}");
        CeReadinessLua.AppendPollLoop(sb);
        Line(sb, "UE5_InjectWaiting = nil");
        Line(sb);

        // ── 3. Report. Every failure path returns BEFORE the success-close. ──
        Line(sb, "if gone then");
        Line(sb, $"  showMessage({CeReadinessLua.GameExitedMessage})");
        // Nothing is left for the record to manage, and the ownership flag is still false: a plain untick.
        Line(sb, CeLuaHygiene.DeferredUntickLua("  "));
        Line(sb, "  return");
        Line(sb, "elseif mb == nil then");
        Line(sb, $"  showMessage({CeReadinessLua.SymbolNeverAppearedMessage})");
        // Nothing the untick could shut down either: UE5_Shutdown is found the way the mailbox was not.
        Line(sb, CeLuaHygiene.DeferredUntickLua("  "));
        Line(sb, "  return");
        Line(sb, "end");
        Line(sb);
        // ⛔ OWNERSHIP. Only reached when THIS record put the DLL to work -- a fresh inject, or a revive of a parked
        // DLL. The "already loaded and serving" path returned first. Claimed before the outcome is reported
        // [INJECT-ROW-OWNS-NOTHING-2026-12-29]: a scan slower than the wait still ends in a pipe server, and the row,
        // which stays ticked, is what stops it. A GLOBAL on purpose: locals do not cross the enable/disable chunk
        // boundary. The process goes with it: CE can have another game open by the time of the untick.
        Line(sb, "UE5_StartedByThisRecord = true");
        Line(sb, "UE5_StartedInPid = getOpenedProcessID()");
        Line(sb, "if state == INIT_FAILED then");
        Line(sb, $"  showMessage({CeReadinessLua.InitFailedMessage})");
        Line(sb, "  return");
        Line(sb, "elseif state ~= INIT_READY and state ~= INIT_SKIPPED then");
        Line(sb, $"  showMessage({CeReadinessLua.TimedOutMessage})");
        Line(sb, "  return");
        Line(sb, "end");
        Line(sb);
        Line(sb, "if state == INIT_SKIPPED then");
        // SKIPPED is not an error: a pipe server IS up, owned by another instance.
        Line(sb, "  dbg('[UE5CEDumper] another instance already owns the pipe -- proceeding')");
        Line(sb, "else");
        Line(sb, "  dbg(string.format('[UE5CEDumper] ready in %.1f sec', waited / 1000))");
        Line(sb, "end");
        Line(sb, "dbg('[UE5CEDumper] pipe: \\\\\\\\.\\\\pipe\\\\UE5DumpBfx_(game PID) -- launch UE5DumpUI.exe and click Connect')");
        CeLuaHygiene.AppendCloseOnSuccess(sb);
        Line(sb, "{$asm}");
    }

    private static void EmitDisable(StringBuilder sb)
    {
        Line(sb, "[DISABLE]");
        Line(sb, "{$lua}");
        Line(sb, "if syntaxcheck then return end");
        CeLuaHygiene.AppendDebugPreamble(sb);
        Line(sb, "-- Stop the pipe server and tear the DLL down. executeCodeEx is fine");
        Line(sb, "-- here (unlike during start-up): by now the game is running normally,");
        Line(sb, "-- so CreateRemoteThread works.");
        Line(sb);
        // ⛔⛔ DID *WE* START IT? This guard, not the symbol probe below, is what stops
        // the disable tearing down somebody else's pipe.
        //
        // The probe below answers "is a DLL loaded", not "did we load it". With a proxy
        // already loaded and serving, the probe SUCCEEDS, because all four proxy .def
        // files export UE5_StopPipeServer. Gated on the probe alone, the quiet no-op
        // would be skipped and UE5_Shutdown would run against a pipe this record never
        // started, ~50 ms after the enable block told the user to go and connect to it.
        //
        // ⚠ And the untick is what fires it: memrec.Active = false RUNS this block, so
        // an enable branch that unticks "so the disable can never run UE5_Shutdown"
        // would invoke the very thing it means to prevent, and the deferred untick
        // makes that automatic rather than needing the user. [B30-REOPEN].
        Line(sb, "-- Only tear down what THIS record started. An enable-path bail-out unticks");
        Line(sb, "-- the record, which RUNS this block -- and a proxy that was already serving");
        Line(sb, "-- exports UE5_StopPipeServer too, so the probe below cannot tell the two");
        Line(sb, "-- apart. This flag can.");
        Line(sb, "if not UE5_StartedByThisRecord then");
        Line(sb, "  dbg('[UE5CEDumper] this record did not start the pipe server -- leaving it alone')");
        CeLuaHygiene.AppendCloseOnSuccess(sb, indent: "  ");
        Line(sb, "  return");
        Line(sb, "end");
        Line(sb);
        Line(sb, "-- ...and only in the process it was started in: a proxy in another game, or in");
        Line(sb, "-- the restarted one, answers the probe below as well.");
        Line(sb, "if UE5_StartedInPid ~= getOpenedProcessID() then");
        Line(sb, "  dbg('[UE5CEDumper] started in another process than the one open now -- leaving this one alone')");
        Line(sb, "  UE5_StartedByThisRecord = false");
        CeLuaHygiene.AppendCloseOnSuccess(sb, indent: "  ");
        Line(sb, "  return");
        Line(sb, "end");
        Line(sb);
        // [ENABLE]'s early bail-outs set memrec.Active = false, which makes CE run
        // THIS block against a DLL that was never loaded. That is a no-op, not a
        // failure — don't shout about it.
        Line(sb, "-- Nothing loaded at all? Also a no-op, and a bare getAddress would THROW");
        Line(sb, "-- here, aborting the chunk. 'nothing to shut down' is not a failure.");
        Line(sb, "local okProbe, probe = pcall(getAddress, 'UE5_StopPipeServer')");
        Line(sb, "if not (okProbe and probe and probe ~= 0) then");
        Line(sb, "  dbg('[UE5CEDumper] nothing loaded -- nothing to shut down')");
        CeLuaHygiene.AppendCloseOnSuccess(sb, indent: "  ");
        Line(sb, "  return");
        Line(sb, "end");
        Line(sb);
        CeLuaHygiene.AppendCallDllHelper(sb);
        Line(sb);
        // UE5_Shutdown ALONE. It is `s_pipeServer.Stop()` plus everything else, and
        // it runs that Stop deliberately AFTER Stark::Shutdown so a pipe thread
        // blocked in EnqueueInvoke gets its -7 and unwinds. Calling
        // UE5_StopPipeServer first inverted that ordering, and — because the CE
        // call times out while the remote thread keeps running — put a second
        // teardown into the process concurrently with the first.
        Line(sb, "local b = callDLL('UE5_Shutdown')");
        Line(sb, "dbg('[UE5CEDumper] shutdown: ' .. tostring(b))");
        // Ownership ends with the teardown. Re-ticking finds the DLL parked, revives it
        // through UE5_AutoStart, and re-claims the flag on the success path above.
        // Without this a second disable would still pass the guard with nothing to stop.
        Line(sb, "UE5_StartedByThisRecord = false");
        // The DLL stays mapped: FreeLibrary on an injected DLL mid-game isn't worth
        // the risk. Re-ticking is a real restart, not a shrug: UE5_Shutdown parks
        // initState at IDLE, [ENABLE] reads that as "parked" and calls UE5_AutoStart,
        // which re-arms Tot's shutdown latch and Mimic's poller -- without that re-arm
        // a Disable would be unrecoverable short of restarting the game.
        Line(sb, "if not b then");
        Line(sb, "  print('[UE5CEDumper] shutdown did not complete cleanly -- check the DLL log.')");
        Line(sb, "else");
        CeLuaHygiene.AppendCloseOnSuccess(sb, indent: "  ");
        Line(sb, "end");
        Line(sb, "{$asm}");
    }

    /// <summary>Append a line with LF-only ending (no CR) for CE compatibility.</summary>
    private static void Line(StringBuilder sb, string text = "")
    {
        sb.Append(text);
        sb.Append('\n');
    }
}
