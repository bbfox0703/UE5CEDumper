--[[
  ue5_invoke_helper.lua
  UE5CEDumper -- UFunction Invoker (mailbox protocol)

  This is the runtime helper required by AA Scripts produced via
  "Copy AA Script (Baked)" in UE5DumpUI. The generated AA Script
  uses findTableFile('ue5_invoke_helper.lua') to locate this code,
  so this file MUST be embedded in your CE table:

    Setup once per .CT:
      1. Save this file next to your .CT (e.g. via Tools ->
         Export CE Helper Lua File... in UE5DumpUI)
      2. In Cheat Engine: Table -> Add File... -> select this file
      3. Save the .CT to bake the file into the table

  All baked AA Scripts will then resolve the helper through
  findTableFile and call invokeUFunction(...).

  Public API (re-declaration-safe, syntax-highlighted):
    ok, err, warn = invokeUFunction(className, funcName, parmsSize, params)   -- warn: 'template' (contract 7+ DLL)
    value   = readUFunctionReturn(offset, valueType)
    freed   = freeInvokeStringBuffers() -- free FString INPUT-param buffers (UNSAFE unless read-only)
    state, warn = setDebugCamera(enable)   -- robust force on/off (1=on,0=off,-1=err,-5=queued,-6=not sent,
                                           -- -17=ON refused: no live CheatManager); warn: see its @return
    state   = getDebugCameraState()    -- 1=on, 0=off, -1=unknown
    ok, why = getOffsetsVerdict()      -- were the DynOff offsets MEASURED? why = the reason when not

  String INPUT params: a param descriptor with type 'fstring' (wide, UE FString)
  or 'fstringn' (narrow, FUtf8String/FAnsiString) takes value = a Lua string; the
  helper allocates a char buffer in the target process and builds the by-value
  { Data, Num, Max } struct in place. See writeFStringInline for the lifetime note.

  Debug Camera memory-record example (one checkbox = camera on/off).
  Both blocks call the SAME DLL export, only the arg differs; the DLL
  reads state, toggles only when needed, and on a disable that the game's
  stripped ToggleDebugCamera can't honour, switches the local player's
  controller back to the original PlayerController:

    [ENABLE]
    {$lua}
    if syntaxcheck then return end
    -- setDebugCamera RAISES on a mailbox failure and returns -1 on a DLL-side error;
    -- either way nothing was applied, so untick the record (a stateful toggle must not
    -- leave a ticked box claiming a cheat that is not on) and report.
    local ok, state = pcall(setDebugCamera, 1)
    if ok and state == -5 then
      -- QUEUED: the game thread did not answer in time, and the toggle WILL still run. Leave the record ticked and
      -- do not tick again -- the toggle is already queued. [W3-DEBUGCAM-QUEUED] (What a second toggle would do when it
      -- drains depends on the engine, so that is not the reason. [DBGCAM-QUEUEDON-UNDO-TEXT])
      showMessage('[Debug Camera] queued -- it will turn on when the game thread is free')
      return
    end
    if not ok or state ~= 1 then
      -- -6: NOT SENT, an earlier OFF is still queued -- tick again once the game responds. [DBGCAM-OFF-OVER-QUEUED-ON]
      -- -17: NOT SENT, no CheatManager is live (UE 5 leaves it out of Shipping by default), and the toggle does nothing on its class
      -- default object. An OFF is never refused, so [DISABLE] never sees it. [DEBUGCAM-FORCEON-CDO]
      local why = (ok and state == -6) and 'not sent -- an earlier OFF is still queued; tick again once the game responds'
                  or (ok and state == -17) and 'not sent -- there is no live CheatManager (UE 5 leaves it out of Shipping by default)'
                  or ok and ('returned state ' .. tostring(state)) or ('error: ' .. tostring(state))
      showMessage('[Debug Camera] could not enable -- ' .. why)
      -- DEFERRED, and armed only AFTER the message: an immediate memrec.Active = false inside
      -- [ENABLE] is a no-op [FREEZEUNTICK-2026-08-20], and so is a timer armed before the modal,
      -- which fires inside it [INVOKE-SAMPLE-UNTICK-BEFORE-MODAL]. And without running [DISABLE]:
      -- nothing was applied, and [DISABLE] would send an OFF [DBGCAM-ENABLE-BLOCKED-UNTICK-REENTERS-DISABLE].
      -- Byte-identical to CeLuaHygiene.DeferredUntickWithoutDisableLua.
      if memrec then local _u=createTimer(nil,false) _u.Interval=50 _u.OnTimer=function(x) x.destroy() if memrec.disableWithoutExecute then memrec.disableWithoutExecute() else memrec.Active = false end end _u.Enabled=true end  -- deferred (CE sets Active AFTER this block), and the disable section is not run: nothing was applied to undo
      return
    end
    {$asm}

    [DISABLE]
    {$lua}
    if syntaxcheck then return end
    -- Guard the call so a mailbox failure does not raise out of the [DISABLE] block. An
    -- untick never puts a modal over the game: that reason goes to a DEBUG session only. [R7-C-04]
    local ok, state = pcall(setDebugCamera, 0)
    if ok and state == -5 then
      -- QUEUED OFF: unlike a queued ON it does not turn the camera off on stock UE 4.18-5.7, so the
      -- camera stays on. Say so ungated (print: still no modal on an untick) and RAISE -- CE keeps a
      -- record ticked when its [DISABLE] fails, so the box keeps matching the camera, and unticking
      -- again once the game responds runs this block again. [DEBUGCAM-QUEUED-OFF-NOESCALATE]
      print('[Debug Camera] OFF did not complete -- the game thread is busy, and a queued OFF does not turn the camera off on most engines. The record stays ticked: untick it again once the game responds.')
      error('[Debug Camera] OFF queued; the camera is still on')
    end
    if ok and state == -6 then
      -- NOT SENT: an earlier ON is still queued and will turn the camera on. Same answer as a queued OFF: say so ungated
      -- and RAISE, so the record stays ticked. [DBGCAM-OFF-OVER-QUEUED-ON]
      print('[Debug Camera] OFF not sent -- an earlier ON is still queued and will turn the camera on. The record stays ticked: untick it again once the game responds.')
      error('[Debug Camera] OFF not sent; an earlier ON is still queued')
    end
    if not ok and (UE5_DEBUG or 0) ~= 0 then print('[Debug Camera] disable error: ' .. tostring(state)) end
    {$asm}

  Constants exposed:
    UE5_INVOKE_HELPER_VERSION  = '1.8'  (a newer copy re-loaded into a session replaces the resident one)
    UE5_INVOKE_PARAMS_OFFSET   = 0x328  (params_data offset within mailbox)
]]

-- ============================================================
-- Version (callers can sanity-check after load)
-- ============================================================

-- Re-load semantics [R7-X5] -- the same shape as the freeze helper's. CE keeps ONE Lua
-- state per session and the generated scripts re-load this file on every [ENABLE]. A bare `if not X then`
-- guard preserves state across a concurrent load, but also keeps the FIRST copy a session loaded for the rest
-- of it, so an update never reaches a table opened before it. The public functions below are
-- therefore gated on VERSION: redefined only when this chunk is NEWER than the resident one, so an update takes
-- effect while a same/older re-load stays a no-op that preserves state (the shared flags keep their own nil-init).
local THIS_HELPER_VERSION = '1.8'   -- 1.4: this gate [R7-X5], and the latch release on a reset mailbox [R7-S3]; 1.5: 'asset'; 1.6: invokeUFunction's third return, the template warning [INVOKE-NONSTATIC-ON-CDO]; 1.7: 'fstring' as UTF-16, and string buffers freed only in their own process; 1.8: a queued call keeps its string buffers, and a busy mailbox is waited for
-- Compare dotted versions: true iff a < b. nil (nothing resident) is the oldest.
local function versionLess(a, b)
  if not a then return true end
  local function parts(v)
    local t = {}
    for n in tostring(v):gmatch('%d+') do t[#t + 1] = tonumber(n) end
    return t
  end
  local pa, pb = parts(a), parts(b)
  for i = 1, math.max(#pa, #pb) do
    local x, y = pa[i] or 0, pb[i] or 0
    if x ~= y then return x < y end
  end
  return false
end
-- Captured ONCE, before the version global is bumped, so every guard below sees the same verdict.
local _invokeOutdated = versionLess(UE5_INVOKE_HELPER_VERSION, THIS_HELPER_VERSION)
if _invokeOutdated then
  UE5_INVOKE_HELPER_VERSION = THIS_HELPER_VERSION
end

-- ============================================================
-- Reentrancy guard
-- ============================================================
-- The DLL exposes a single-slot mailbox (g_invokeMailbox in
-- Mimic.cpp). If two CE-Lua callers write the className /
-- funcName / paramsData fields concurrently the in-flight call
-- gets corrupted -- both callers may observe status=DONE while
-- the DLL only executed one (Frankenstein) request. CE's Lua
-- `sleep(1)` does NOT pump Windows messages (CE's lua_sleep is a bare Sleep) --
-- the pump() next to it is what keeps timer / synchronize
-- callbacks CAN fire reentrantly inside waitDone's poll loop.
--
-- This flag serializes invokes within a single Lua engine. The
-- DLL side has no busy-rejection of its own; this is the only
-- guard. The `if nil` init pattern preserves the flag across
-- helper re-loads (multiple AA Scripts loading the helper file
-- in the same session) so a concurrent in-flight call isn't
-- silently cleared.
if _ue5_invoke_busy == nil then
  _ue5_invoke_busy = false
end

-- ============================================================
-- Mailbox layout (must match dll/src/Mimic.h MailboxData struct)
-- ============================================================

local OFF_CMD       = 0x000  -- int32: command (write LAST to trigger)
local OFF_STATUS    = 0x004  -- int32: status (poll for STATUS_DONE=1)
local OFF_RESULT    = 0x008  -- int32: result code (0 = success)
local OFF_INSTANCE  = 0x010  -- uint64: UObject*
local OFF_UFUNC     = 0x018  -- uint64: UFunction*
local OFF_PARMS_SZ  = 0x020  -- uint16: ParmsSize
local OFF_NUM_PARMS = 0x022  -- uint16: NumParms
local OFF_FLAGS     = 0x024  -- uint32: FunctionFlags
local OFF_CLASS     = 0x028  -- char[256]: class name
local OFF_FUNC      = 0x128  -- char[256]: function name
local OFF_ERR       = 0x228  -- char[256]: error message
local OFF_PARAMS    = 0x328  -- uint8[1024]: inline params buffer
local OFF_OUT_FLAGS = 0x72C  -- uint32: cmdOutFlags (contract 3+; past the end of a contract 1-2 mailbox)
-- [INVOKE-NONSTATIC-ON-CDO] The invoke family's warning bit in cmdOutFlags, published from this contract on. This
-- helper still CLAIMS contract 1, so it reads the word only when the DLL's own number says it is published.
local INV_OUT_NONSTATIC_ON_TEMPLATE = 2
local MAILBOX_CONTRACT_INVOKE_OUT = 7

local CMD_INVOKE_BY_NAME = 4
local STATUS_DONE        = 1
local STATUS_IDLE        = 0    -- untouched: the DLL never picked the command up
local CMD_IDLE           = 0    -- the DLL clears cmd back to this when it finishes
local CMD_OFFSETS_VERDICT = 16  -- [W5-OFFSETS-MAILBOX] were the DynOff offsets measured? (contract 5+)

-- Default invoke timeout (ms). UE5DumpUI's per-game override only
-- affects the DLL side; this Lua-side timeout guards against the
-- mailbox poll loop hanging if the game thread stops responding.
local INVOKE_QUEUED = -5           -- UE5_CallProcessEventEx: the game thread did not answer in time, the call stays queued
local DEFAULT_TIMEOUT_MS = 10000

-- Exported so callers can do `local p = mb + UE5_INVOKE_PARAMS_OFFSET`
-- to read return values directly (advanced usage; prefer
-- readUFunctionReturn for typed reads).
if not UE5_INVOKE_PARAMS_OFFSET then
  UE5_INVOKE_PARAMS_OFFSET = OFF_PARAMS
end

-- ============================================================
-- Internal helpers (file-local -- no global pollution)
-- ============================================================

-- ============================================================
-- CE Lua <-> DLL contract check
-- ============================================================
-- Versioned on the CONTRACT (mailbox offsets, Cmd values, per-command ops,
-- status/result meanings), NOT on the build number: a .CT saved months ago stays
-- valid against a newer DLL as long as nothing it depends on moved. The DLL
-- publishes a RANGE so the two failure directions can be told apart -- too-old
-- script means regenerate, too-old DLL means update the DLL. See dll/src/Mimic.h.
local UE5_SCRIPT_CONTRACT = 1

-- Returns true, or false + a message. Call BEFORE writing to the mailbox: if the
-- layout moved, writing first scribbles on whatever now lives at those offsets.
local function checkContract()
  local cv = getAddressSafe('g_mailboxContract')
  if not cv or cv == 0 then cv = getAddressSafe('UE5Dumper.g_mailboxContract') end
  if not cv or cv == 0 then
    return false, 'this UE5Dumper.dll is older than this script (no contract symbol) -- update the DLL'
  end
  local magic = readInteger(cv + 0x00)
  if magic == 0 then
    -- [DUMPER-SECOND-COPY-AUTOSTART] A later copy of the dumper took this process over, could not serve this copy's
    -- mailbox and cleared its magic (Land::TakeMailbox): not a stale address, and re-injecting resolves the same copy.
    local c, m = readInteger(cv + 0x04), readInteger(cv + 0x08)
    if c and m and m >= 1 and c >= m and c < 1000 then
      return false, 'another copy of UE5Dumper took over this game process, and this script resolved the copy it replaced, whose mailbox the new copy cannot serve -- one of the two copies is out of date, the proxy DLL in the game folder or the DLL injected later: update the older one, or remove the proxy, then restart the game'
    end
  end
  if magic ~= 1127564629 then
    return false, 'the contract symbol resolved to the wrong memory (stale address) -- re-inject the DLL'
  end
  local cur, min = readInteger(cv + 0x04), readInteger(cv + 0x08)
  if UE5_SCRIPT_CONTRACT < min then
    return false, string.format(
      'this script is too old for the DLL (script %d, DLL needs %d+) -- regenerate the table',
      UE5_SCRIPT_CONTRACT, min)
  end
  if UE5_SCRIPT_CONTRACT > cur then
    return false, string.format(
      'the DLL is older than this script (script %d, DLL speaks %d) -- update UE5Dumper.dll',
      UE5_SCRIPT_CONTRACT, cur)
  end
  return true, cur   -- the DLL's own contract, for outputs newer than this helper's claim
end

local function findMailbox()
  local mb = getAddressSafe('g_invokeMailbox')
  if not mb or mb == 0 then
    mb = getAddressSafe('UE5Dumper.g_invokeMailbox')
  end
  if not mb or mb == 0 then
    error('[ue5_invoke] g_invokeMailbox symbol not found -- ' ..
          'is UE5Dumper.dll injected? (Check the proxy DLL or CE -> ' ..
          'Add this process / Inject DLL.)')
  end
  -- Validated HERE because every path reaches the mailbox through this function,
  -- and it has to happen before the caller writes anything: if the layout moved,
  -- a write lands on whatever now occupies those offsets.
  local ok, why = checkContract()
  if not ok then error('[ue5_invoke] ' .. why) end
  return mb, why   -- on success checkContract's second value is the DLL's contract
end

local function writeMbStr(mb, off, str)
  local b = {}
  local len = math.min(#str, 255)
  for i = 1, len do b[#b + 1] = string.byte(str, i) end
  b[#b + 1] = 0  -- null terminator
  writeBytes(mb + off, b)
end

-- ============================================================
-- FString / FUtf8String / FAnsiString INPUT params (by value)
-- ============================================================
-- A UE string param is passed BY VALUE: the params buffer holds the whole
-- 16-byte struct { CharT* Data; int32 ArrayNum; int32 ArrayMax } INLINE, not a
-- pointer to it. So we allocate a Data buffer in the TARGET process, write the
-- characters + null terminator, and stamp the three struct fields.
--
-- LIFETIME: allocations are tracked in _ue5_invoke_str_bufs and are NOT freed
-- automatically. Freeing is unsafe if the callee kept the pointer, and the
-- buffer is CE-allocated (not UE's FMemory) so the game must NEVER free it.
-- Call freeInvokeStringBuffers() manually only when every such call merely READ
-- the string. Leaking a few small buffers is the safe default for one-shot cheats.
if _ue5_invoke_str_bufs == nil then
  _ue5_invoke_str_bufs = {}
end

-- Free the tracked buffers and forget them. The list outlives the game it was filled in, and in another process the
-- same addresses belong to somebody else: then it is only forgotten (_ue5_invoke_str_pid says whose they are).
local function releaseStringBuffers()
  local freed = 0
  if _ue5_invoke_str_bufs and _ue5_invoke_str_pid == getOpenedProcessID() then
    for _, a in ipairs(_ue5_invoke_str_bufs) do
      if a and a ~= 0 then deAlloc(a); freed = freed + 1 end
    end
  end
  _ue5_invoke_str_bufs = {}
  return freed
end

-- Forget the tracked buffers without freeing them, for a call that ended without having run: it is still in the
-- game thread's queue with their addresses in its params, and will read them when the thread comes back. A small leak
-- instead of a use-after-free, as the pipe's own invoke does. [INVOKE-QUEUED-STRING-FREED-2026-12-30]
local function keepStringBuffers()
  _ue5_invoke_str_bufs = {}
end

-- Build a by-value UE string at (pd + off). wide=true -> UTF-16LE (FString);
-- wide=false -> raw bytes (FUtf8String is UTF-8, FAnsiString is ANSI).
local function writeFStringInline(pd, off, s, wide)
  s = tostring(s or '')
  local n = #s
  local bytes = {}
  local buf
  if wide then
    -- s is UTF-8 (CE's text is), the game's string UTF-16LE: n becomes the count of 16-bit units, two for a
    -- character beyond U+FFFF. Refused rather than guessed when s is not UTF-8 (CE's VM lets a surrogate through).
    local function unit(u) bytes[#bytes + 1] = u % 256; bytes[#bytes + 1] = u // 256 end
    local valid = utf8.len(s) ~= nil
    if valid then
      for _, c in utf8.codes(s) do
        if c >= 0xD800 and c <= 0xDFFF then valid = false; break end
        if c < 0x10000 then unit(c)
        else unit(0xD800 + (c - 0x10000) // 0x400); unit(0xDC00 + (c - 0x10000) % 0x400) end
      end
    end
    if not valid then
      error(string.format("[ue5_invoke] the string param at +%d is not valid UTF-8 text -- the invoke was NOT sent", off))
    end
    n = #bytes // 2
    unit(0)                               -- L'\0'
    buf = allocateMemory(#bytes)
  else
    for i = 1, n do
      bytes[#bytes + 1] = string.byte(s, i)
    end
    bytes[#bytes + 1] = 0                 -- '\0'
    buf = allocateMemory(n + 1)
  end
  -- CE returns nil when the target-process allocation fails. Unchecked, the three
  -- writes below would still run: Data = 0 with ArrayNum = ArrayMax = n+1, i.e. an FString
  -- that PROMISES n+1 characters at address 0, handed straight to a live UFunction.
  -- The length must never be published for a buffer that does not exist, so this
  -- raises before any of them.
  if buf == nil or buf == 0 then
    error(string.format(
      "[ue5_invoke] could not allocate %d bytes in the target process for the " ..
      "string param at +%d -- the invoke was NOT sent (no partial FString written)",
      #bytes, off))
  end
  writeBytes(buf, bytes)
  writeQword(pd + off, buf)               -- Data
  writeInteger(pd + off + 8,  n + 1)      -- ArrayNum (incl null)
  writeInteger(pd + off + 12, n + 1)      -- ArrayMax
  _ue5_invoke_str_bufs[#_ue5_invoke_str_bufs + 1] = buf
  _ue5_invoke_str_pid = getOpenedProcessID()
end

-- Stamp a list of baked params into the buffer at `base`. Each entry is
-- { name, type, offset, value, size? }. Split out of writeBakedParams so a
-- nested 'fstruct' member table can recurse (offsets RELATIVE to the struct
-- base) -- hence the explicit base + region size rather than assuming the
-- mailbox layout. Does NOT zero the buffer (writeBakedParams does that once).
local function writeParams(base, regionSize, params)
  if not params then return end

  -- Every write MUST stay inside the caller's region. A param whose offset+width runs
  -- past regionSize would scribble past the params buffer and, at the TOP level, past
  -- g_invokeMailbox itself. Refuse rather than corrupt.
  local function bound(off, width, name)
    if off < 0 or off + width > regionSize then
      error(string.format(
        "[ue5_invoke] param '%s' at +%d (%d bytes) exceeds the %d-byte params region " ..
        "-- refusing to write past the mailbox", tostring(name), off, width, regionSize))
    end
  end
  -- Fixed byte-widths for the scalar / pointer types. fstring / fstringn / fstruct
  -- bound themselves below (16-byte struct / computed size); the container types
  -- write nothing but still keep their declared slot in-region.
  local WIDTHS = {
    bool = 1, byte = 1, int16 = 2, uint16 = 2, int32 = 4, uint32 = 4, enum = 4,
    int64 = 8, uint64 = 8, qword = 8, float = 4, double = 8,
    pointer = 8, object = 8, class = 8, name = 8, soft = 8, weak = 8, lazy = 8, asset = 8, interface = 8,
  }

  for i, p in ipairs(params) do
    local v    = p.value or 0
    local off  = p.offset or 0
    local t    = p.type or 'int32'
    local size = p.size            -- optional explicit byte size (any type)
    local w    = WIDTHS[t]
    if w then bound(off, w, p.name) end

    if t == 'bool' then
      local on = (v ~= 0 and v ~= false)
      local m = p.mask
      -- [A3-FIRE-STRUCT-BOOLMASK] A PACKED bool (a struct sub-field sharing its byte with sibling
      -- bools, e.g. FHitResult's bBlockingHit / bStartPenetrating) carries its single-bit mask:
      -- set or clear only that bit. A whole-byte write zeroed the sibling or landed on bit 0.
      -- No mask (native / unresolved) keeps the whole-byte 0x01 / 0x00 write.
      if type(m) == 'number' and m > 0 and m < 0xFF and (m & (m - 1)) == 0 then
        local cur = readBytes(base + off, 1, true)[1] or 0
        writeBytes(base + off, { on and (cur | m) or (cur & (0xFF ~ m)) })
      else
        writeBytes(base + off, { on and 1 or 0 })
      end
    elseif t == 'byte' then
      writeBytes(base + off, { math.floor(v) % 256 })
    elseif t == 'int16' or t == 'uint16' then
      writeSmallInteger(base + off, math.floor(v))
    elseif t == 'int32' or t == 'uint32' or t == 'enum' then
      writeInteger(base + off, math.floor(v))
    elseif t == 'int64' or t == 'uint64' or t == 'qword' then
      writeQword(base + off, v)
    elseif t == 'float' then
      writeFloat(base + off, v)
    elseif t == 'double' then
      writeDouble(base + off, v)
    elseif t == 'pointer' or t == 'object' or t == 'class'
           or t == 'name' or t == 'soft' or t == 'weak'
           or t == 'interface' then
      -- A weak / soft value is the picked object's address: the DLL swaps it for the engine's own before the call.
      writeQword(base + off, v)
    elseif t == 'lazy' then
      -- [VND584-01] Found by a GUID nothing here can make: only 0 (null) can be sent, and writeBakedParams has already
      -- zeroed the slot. As a pointer the value would go out as an address the engine reads as a weak pair, while FIRE
      -- and the CE form refuse the same input.
      if v ~= 0 and v ~= nil and v ~= false then
        error(string.format("[ue5_invoke] param '%s' is a lazy pointer -- it is found by a GUID this cannot make, " ..
                            "so only value=0 (null) can be sent", tostring(p.name or '?')))
      end
    elseif t == 'asset' then
      -- [ASSETPTR-BAKED-TOKEN] UE 4.11-4.17's TAssetPtr: the weak pair, then the path as an FString that would have to
      -- be allocated inside the game. Only 0 (null) can be sent, and the slot is already zeroed; FIRE and the CE form
      -- refuse the same input.
      if v ~= 0 and v ~= nil and v ~= false then
        error(string.format("[ue5_invoke] param '%s' is an asset pointer -- its path is a string inside the game this " ..
                            "cannot build, so only value=0 (null) can be sent", tostring(p.name or '?')))
      end
    elseif t == 'fstring' then
      -- Wide UE FString INPUT param (value = Lua string). Pass p.value, NOT v:
      -- `v = p.value or 0` turns a MISSING string into 0 -> the literal "0" written
      -- into the game. p.value (nil -> "" inside writeFStringInline) is an empty
      -- FString -- an honest default, not a fabricated value.
      bound(off, 16, p.name)                        -- {Data(8), Num(4), Max(4)} = 16
      writeFStringInline(base, off, p.value, true)
    elseif t == 'fstringn' then
      -- Narrow FUtf8String / FAnsiString INPUT param. p.value, not v -- see 'fstring' above.
      bound(off, 16, p.name)                        -- {Data(8), Num(4), Max(4)} = 16
      writeFStringInline(base, off, p.value, false)
    elseif t == 'tarray' or t == 'tmap' or t == 'tset' or t == 'delegate' then
      bound(off, size or 0, p.name)   -- writes nothing, but keep the slot in-region
      -- BakedScriptGenerator.MapToHelperType CAN emit these (a TArray/TMap/TSet or
      -- a delegate INPUT param). Without this branch the error at the bottom of this
      -- chain would abort the WHOLE invoke, and such a UFunction could not be called
      -- at all from an exported script.
      --
      -- Nothing is written, deliberately: writeBakedParams zeroes the entire params
      -- buffer first, and all-zero IS the default-constructed empty value for each of
      -- these -- TArray/TSet/TMap { Data = nullptr, Num = 0, Max = 0 } and an unbound
      -- FScriptDelegate { null object, NAME_None }. A nested fstruct recursion zeroes
      -- its own sub-region too, so the same holds there.
      --
      -- A value the caller actually supplied cannot be honoured (it would need
      -- engine-allocated storage), so it is refused rather than silently dropped:
      -- passing the empty default when the caller asked for contents is a different
      -- wrong answer, not a better one.
      if v ~= 0 and v ~= nil and v ~= false then
        error(string.format(
          "[ue5_invoke] param '%s' is a %s -- an EMPTY one is passed by leaving " ..
          "value=0; a populated %s cannot be built from CE Lua (it needs " ..
          "engine-allocated storage)",
          tostring(p.name or '?'), t, t))
      end
    elseif t == 'ftext' then
      -- NOT grouped with the containers above. An all-zero FText is not an empty
      -- FText: its text-data pointer is null and every accessor dereferences it, so
      -- whatever reads it can crash -- the callee, or later code reading what the callee
      -- stored. Passing it survives (copy and destroy skip a null), but nothing here can
      -- tell whether anything will read it, so refuse.
      error(string.format(
        "[ue5_invoke] param '%s' is an ftext -- an FText cannot be built from CE Lua " ..
        "(it holds a shared reference the engine allocates), and a zeroed one is not an " ..
        "empty FText: a function that reads it can crash the game. Invoke a wrapper that " ..
        "takes an FString instead.",
        tostring(p.name or '?')))
    elseif t == 'fstruct' then
      -- By-value UE struct param. Size resolution: explicit p.size wins
      -- (the generator now emits it); else infer from the next member's
      -- offset; else consume the rest of the region. value == a member
      -- table -> recurse and stamp fields; anything else -> zero-fill only.
      local structSize = size
      if not structSize then
        if i < #params then
          structSize = (params[i + 1].offset or 0) - off
        else
          structSize = regionSize - off
        end
      end
      if structSize < 0 then structSize = 0 end
      bound(off, structSize, p.name)   -- the struct region must fit the parent
      -- Zero the struct region in one write. writeBakedParams already wiped
      -- the top-level buffer, but a nested recursion runs on a sub-region
      -- the caller did not pre-zero, so keep this local wipe.
      if structSize > 0 then
        local zeros = {}
        for j = 1, structSize do zeros[j] = 0 end
        writeBytes(base + off, zeros)
      end
      if type(v) == 'table' then
        writeParams(base + off, structSize, v)
      end
    else
      error(string.format(
        "[ue5_invoke] Unknown param type '%s' for '%s' -- " ..
        "supported: bool/byte/int16/uint16/int32/uint32/enum/int64/uint64/qword/" ..
        "float/double/pointer/object/class/name/soft/weak/lazy/asset/interface/" ..
        "fstring/fstringn/fstruct/tarray/tmap/tset/delegate",
        tostring(t), tostring(p.name or '?')))
    end
  end
end

-- Zero the whole params buffer (clears stale data from the previous invoke --
-- the mailbox is a single shared slot reused across every call) then stamp
-- the baked params.
-- The whole 1024-byte region, not the caller's parmsSize. The DLL passes
-- sizeof(MailboxData::paramsData) -- a flat 1024 -- to UE5_CallProcessEventEx
-- (dll/src/Mimic.cpp), which copies all of it into the request it owns and hands
-- that to ProcessEvent. Zeroing only parmsSize would leave every byte past it holding
-- the PREVIOUS command's data, and whenever parmsSize understates the UFunction's real
-- ParmsSize -- stale metadata, or a generator that counted only the params it knew
-- about -- those bytes are read as live parameters.
--
-- One writeBytes rather than a per-byte loop: a loop costs one CE round trip PER BYTE.
--
-- writeParams still gets `parmsSize` as its region size: that is the CALLER's
-- declared extent and drives the fstruct size-inference fallback, which must not
-- silently grow to 1024.
local PARAMS_REGION_BYTES = 1024   -- sizeof(MailboxData::paramsData), dll/src/Mimic.h

local function writeBakedParams(mb, parmsSize, params)
  local PD = mb + OFF_PARAMS
  local zeros = {}
  for i = 1, PARAMS_REGION_BYTES do zeros[i] = 0 end
  writeBytes(PD, zeros)
  writeParams(PD, parmsSize, params)
end

-- Wait for the mailbox round-trip to finish. Mirrors ue5_freeze_helper.lua's waitDone
-- deliberately: the two helpers load independently, so the shape is duplicated rather
-- than shared, and they must not drift.
--
-- The limit is REAL milliseconds from getTickCount() (present in CE's Lua Engine,
-- returns ms), never a count of sleep(1) calls: sleep(1) takes ~15 ms in CE -- the
-- ~64 Hz Windows scheduler tick -- so a limit of 10000 iterations is ~155 seconds, not
-- 10000ms. The iteration count is only a fallback for a CE build without getTickCount(),
-- at ~15 ms per iteration.
--
-- STATUS_IDLE at the deadline means the DLL never picked the command up at all, which is
-- a different fault from a wedged one and is usually a stale g_invokeMailbox address.
-- The DLL's own error string is only meaningful once it HAS taken the command.
local function waitDone(mb, timeoutMs)
  local limit = timeoutMs or DEFAULT_TIMEOUT_MS
  local tick  = (type(getTickCount) == 'function') and getTickCount or nil
  -- Keep CE's window alive: its Lua sleep is a bare Sleep and pumps nothing. Prefer
  -- processMessagesPaintOnly -- CE's own docs call processMessages "not recommended"
  -- and paint-only ignores mouse/keyboard, so it cannot re-enter us. Feature-tested
  -- rather than version-gated: it is absent from the 7.5 source and present in the
  -- 7.7 binary, so the introducing version is unknown, and an undefined global is
  -- nil in Lua rather than an error.
  local pump  = (type(processMessagesPaintOnly) == 'function')
                and processMessagesPaintOnly or processMessages
  local t0, iters = tick and tick() or 0, 0
  local st = readInteger(mb + OFF_STATUS)
  while st ~= STATUS_DONE do
    -- processMessages keeps CE's window alive while we block. CE's Lua sleep is a
    -- bare Win32 Sleep and does NOT pump messages, so without this the whole
    -- timeout is a frozen Cheat Engine.
    sleep(1); pump()
    iters = iters + 1
    st = readInteger(mb + OFF_STATUS)
    -- nil is not a status. readInteger returns nil once the process is gone and
    -- `nil ~= STATUS_DONE` is true, so without this the loop burns the whole
    -- deadline and then matches none of the branches below (status=nil).
    --
    -- Exactly ONE deadline governs -- see ue5_freeze_helper.lua's waitDone. An iteration
    -- fallback kept LIVE beside getTickCount() would race the real deadline and print a
    -- "%dms" that was not the arm that fired. The two helpers duplicate this shape
    -- deliberately and must not drift: a change here goes to both.
    local over
    if st == nil then
      over = true
    elseif tick then
      over = (tick() - t0 >= limit)                  -- REAL-ms deadline
    else
      over = (iters >= math.floor(limit / 15))       -- fallback: no getTickCount
    end
    if st ~= STATUS_DONE and over then
      if st == nil then
        return false, 'the mailbox could not be read -- the game process has ' ..
          'most likely exited (if it is running, re-inject UE5Dumper.dll)'
      end
      -- Name the time that ACTUALLY elapsed when a clock is available, so the number
      -- reports the arm that fired rather than always echoing `limit`.
      local shownMs = tick and (tick() - t0) or limit
      if st == STATUS_IDLE then
        return false, string.format(
          'Mailbox timeout after %dms -- the DLL never picked this up ' ..
          '(stale g_invokeMailbox address? re-inject, or re-enable the table)', shownMs)
      end
      -- The DLL never clears errorMsg: its pickup sets status = PROCESSING and
      -- leaves the field alone (dll/src/Mimic.cpp), and only a FAILURE writes it.
      -- So this read returns the PREVIOUS command's message unless the caller wiped
      -- it -- which invokeUFunction does before every send. The empty-string arm is
      -- explicit because `x or 'timeout'` does NOT fire for '' (an empty string is
      -- truthy in Lua).
      local err = readString(mb + OFF_ERR, 256)
      if err == nil or err == '' then err = 'no message from the DLL' end
      return false, string.format(
        'Mailbox timeout after %dms -- the DLL took the command but did not ' ..
        'finish it (status=%d, %s)', shownMs, st, err)
    end
  end
  return true
end

-- Bounded wait for the DLL to be idle, before the first write of a request. _ue5_invoke_busy knows this helper's own
-- calls only: a generated script writes the mailbox directly, and one that timed out leaves its command running there.
-- false = still running, and nothing may be written. An unreadable mailbox is not a busy one: the call itself
-- reports that. [INVOKE-BUSY-MAILBOX-2026-12-30]
local IDLE_WAIT_MS = 1500        -- CeMailboxLayout.MailboxIdleWaitMs: what the generated scripts allow
local MAILBOX_BUSY = '[ue5_invoke] the DLL mailbox is busy with another command -- nothing was sent, try again in a moment'
local function waitIdle(mb)
  local tick = (type(getTickCount) == 'function') and getTickCount or nil
  local pump = (type(processMessagesPaintOnly) == 'function')
               and processMessagesPaintOnly or processMessages
  local t0, iters = tick and tick() or 0, 0
  while true do
    local cmd = readInteger(mb + OFF_CMD)
    if cmd == nil or cmd == CMD_IDLE then return true end
    local over
    if tick then over = (tick() - t0 >= IDLE_WAIT_MS) else over = (iters >= IDLE_WAIT_MS // 15) end
    if over then return false end
    sleep(1); pump(); iters = iters + 1
  end
end

local function readErrMsg(mb)
  local s = readString(mb + OFF_ERR, 256)
  if s and #s > 0 then return s end
  return 'Unknown error'
end

-- ============================================================
-- Public API: invokeUFunction
-- ============================================================
-- Re-declaration guard so multiple AA scripts loading this helper
-- don't redefine functions and lose state.
if not invokeUFunction or _invokeOutdated then

  --- Invoke a UFunction by class name + function name with baked params.
  ---
  --- Uses CMD_INVOKE_BY_NAME -- the DLL handles findInstance +
  --- findFunction in one mailbox round-trip.
  ---
  --- @param className string  e.g. 'PlayerCharacter'. The DLL takes a live
  ---                          object of the class so named or of a subclass,
  ---                          else that class's own default object; a name no
  ---                          class has (as here, for BP_PlayerCharacter_C) is
  ---                          matched as part of a class name
  --- @param funcName  string  e.g. 'AddMoney'
  --- @param parmsSize number  Total params buffer size in bytes: where the
  ---                          function's parameter chain ends, which the
  ---                          UI bakes (BakedScriptGenerator.BakedParmsSize)
  ---                          -- not the tail's ParmsSize, another field
  ---                          under a wrong UE version. It gates the slab
  ---                          below and bounds every write; the DLL also
  ---                          refuses a block past the slab on its own.
  --- @param params    table   Array of param descriptors:
  ---                          { { name=..., type='int32',
  ---                              offset=0, value=1000 }, ... }
  ---                          See writeBakedParams for supported types.
  --- @return boolean ok       True on success
  --- @return string|nil err   Error message on failure (nil on success)
  --- @return string|nil warn  'template' when the DLL (contract 7+) reports that the function is not static and
  ---                          the object is a class default object or another template, where it may do
  ---                          nothing; set once the call reached dispatch, whether or not it then succeeded,
  ---                          but nil when this helper's own wait ran out first (ok is false then). nil
  ---                          otherwise, and always nil from an older DLL. [INVOKE-NONSTATIC-ON-CDO]
  function invokeUFunction(className, funcName, parmsSize, params)
    -- Input validation BEFORE the busy check so bad args from a
    -- concurrent caller surface as the real validation error
    -- instead of getting hidden by a busy state from someone else.
    if type(className) ~= 'string' or #className == 0 then
      return false, 'className must be a non-empty string'
    end
    if type(funcName) ~= 'string' or #funcName == 0 then
      return false, 'funcName must be a non-empty string'
    end
    parmsSize = parmsSize or 0
    if parmsSize < 0 or parmsSize > 1024 then
      return false, string.format(
        'parmsSize %d out of range (0..1024)', parmsSize)
    end

    -- Reentrancy guard: refuse to touch the mailbox if another
    -- invoke is mid-flight in this Lua engine. Returning a clean
    -- 'busy' error beats silently corrupting the in-flight call.
    -- A previous call that TIMED OUT left the flag set on purpose: the DLL had taken
    -- the command and not finished, so the mailbox was still its. Ask the DLL whether
    -- it has finished since, rather than latching this Lua-local boolean for the rest
    -- of the session -- it publishes status and cmd itself.
    -- [R7-S3] Released on cmd IDLE whatever the status: the DLL clears cmd only after finishing, and a re-inject /
    -- re-enable memsets the mailbox (status 0, cmd 0), which a DONE-only test would never release. An unreadable
    -- mailbox (gone) is released too.
    if _ue5_invoke_busy and _ue5_invoke_stale_mb then
      local cmd = readInteger(_ue5_invoke_stale_mb + OFF_CMD)
      if cmd == nil or cmd == CMD_IDLE then
        _ue5_invoke_busy, _ue5_invoke_stale_mb = false, nil
      end
    end

    if _ue5_invoke_busy then
      if _ue5_invoke_stale_mb then
        return false,
          '[ue5_invoke] the previous invoke timed out and the DLL is STILL holding ' ..
          'the mailbox -- sending now would overwrite the class/function/params of a ' ..
          'call that is mid-flight. Wait for the game thread to come back (this ' ..
          'clears itself once the DLL reports done), or re-inject if it never does.'
      end
      return false,
        '[ue5_invoke] busy -- another script is mid-call. ' ..
        'Serialize your AA Scripts or guard with synchronize().'
    end

    -- Set busy = true around the mailbox-touching body. The pcall
    -- wrapper ensures the flag is ALWAYS cleared, even if any
    -- write/read throws (e.g. mailbox address turned invalid).
    _ue5_invoke_busy = true
    local pok, ok_or_err, err_or_nil, warn_or_nil = pcall(function()
      -- Reclaim the PREVIOUS invoke's FString buffers before this one allocates more.
      -- A call that did not finish took its buffers off the list (keepStringBuffers), so
      -- the ones left belong to a call whose ProcessEvent has long returned, and
      -- any well-behaved callee that kept the string deep-copied it (FString assignment
      -- allocates its own storage). Freeing HERE -- not on completion -- gives maximum
      -- settle time and bounds the leak to a single invoke's worth: a one-shot cheat
      -- still leaks the same few small buffers (there is no next invoke), which is
      -- the safe default, while a repeated invoke does not accumulate unbounded.
      -- The opt-in freeInvokeStringBuffers() remains for the read-only fast
      -- path.
      releaseStringBuffers()

      local ok_mb, mb, dllContract = pcall(findMailbox)
      if not ok_mb then
        return false, tostring(mb)
      end
      if not waitIdle(mb) then return false, MAILBOX_BUSY end

      -- Marshal the request into the mailbox.
      writeMbStr(mb, OFF_CLASS, className)
      writeMbStr(mb, OFF_FUNC, funcName)
      local ok_p, err_p = pcall(writeBakedParams, mb, parmsSize, params)
      if not ok_p then
        return false, tostring(err_p)
      end

      -- Wipe the DLL's error field before sending. Nothing else does: the DLL's
      -- pickup sets status = PROCESSING and leaves errorMsg untouched, so a timeout
      -- would report whatever the LAST failure left there as THIS command's reason --
      -- the guessed diagnosis CLAUDE.md forbids. One NUL is enough; the DLL writes
      -- from byte 0 whenever it has something real to say.
      writeByte(mb + OFF_ERR, 0)

      -- Clear status, then write CMD last to trigger the DLL.
      writeInteger(mb + OFF_STATUS, 0)
      writeInteger(mb + OFF_CMD, CMD_INVOKE_BY_NAME)

      -- Poll until the DLL's mailbox handler reports done.
      local ok_w, err_w = waitDone(mb, DEFAULT_TIMEOUT_MS)
      if not ok_w then
        -- Remember that the mailbox may still be the DLL's. Without this latch the busy
        -- flag below would be cleared here too, and the next invoke would overwrite
        -- className / funcName / params underneath an in-flight ProcessEvent and be
        -- reported OK though it never ran.
        _ue5_invoke_stale_mb = mb
        keepStringBuffers()          -- the DLL can still end this call as queued
        return false, err_w
      end

      -- [INVOKE-NONSTATIC-ON-CDO] Read only after the DLL finished, and only from a DLL that publishes the bit: below
      -- contract 7 the word is another command's, or past the end of the mailbox.
      local warn = nil
      if (tonumber(dllContract) or 0) >= MAILBOX_CONTRACT_INVOKE_OUT then
        local outFlags = readInteger(mb + OFF_OUT_FLAGS) or 0
        if outFlags % (2 * INV_OUT_NONSTATIC_ON_TEMPLATE) >= INV_OUT_NONSTATIC_ON_TEMPLATE then warn = 'template' end
      end

      local result = readInteger(mb + OFF_RESULT, true)   -- signed: rc is int32
      if result == INVOKE_QUEUED then keepStringBuffers() end
      if result ~= 0 then
        return false, string.format(
          '%s::%s -> result=%d (%s)',
          className, funcName, result, readErrMsg(mb)), warn
      end

      return true, nil, warn
    end)
    -- Released only when the mailbox is ours again. A timeout sets
    -- _ue5_invoke_stale_mb above and the guard stays up until the DLL publishes
    -- status=DONE / cmd=IDLE, which the entry check re-tests on the next call.
    if not _ue5_invoke_stale_mb then
      _ue5_invoke_busy = false
    end

    if not pok then
      -- Hard error inside the body (raised, not returned). pcall
      -- captured the message as ok_or_err.
      return false, tostring(ok_or_err)
    end
    -- Soft return path: inner function returned (ok, err, warn)
    return ok_or_err, err_or_nil, warn_or_nil
  end

  registerLuaFunctionHighlight('invokeUFunction')
end

-- ============================================================
-- Public API: readUFunctionReturn
-- ============================================================
if not readUFunctionReturn or _invokeOutdated then

  --- Read a return value (or out-param) from the params buffer
  --- after a successful invokeUFunction call.
  ---
  --- @param offset    number  Byte offset within params_data
  ---                          (typically the function's return-value
  ---                          offset from UFunction metadata)
  --- @param valueType string  One of: 'int32' (default, SIGNED), 'int16'
  ---                          (SIGNED), 'uint32'/'dword', 'uint16'/'word',
  ---                          'float', 'double', 'bool', 'byte',
  ---                          'uint64'/'qword', 'int64'.
  ---                          'int64' reads the same eight bytes as 'qword';
  ---                          Lua integers are 64-bit two's complement, so the
  ---                          value is already signed. It is spelled separately
  ---                          because the generator emits that word for
  ---                          Int64Property and for 8-byte EnumProperty, and an
  ---                          unrecognised spelling silently falls through to
  ---                          the 4-byte default. [RETINT64-2026-08-24]
  ---                          The signed spellings are the ones a UFunction
  ---                          return value normally wants: CE reads unsigned
  ---                          unless told otherwise, so -1 would come back
  ---                          as 4294967295. The unsigned spellings are kept
  ---                          for callers that want the raw magnitude.
  --- @return number|nil       The decoded value, or nil if the
  ---                          mailbox cannot be located
  function readUFunctionReturn(offset, valueType)
    local ok_mb, mb = pcall(findMailbox)
    if not ok_mb then return nil end

    local addr = mb + OFF_PARAMS + (offset or 0)

    if valueType == 'float' then
      return readFloat(addr)
    elseif valueType == 'double' then
      return readDouble(addr)
    elseif valueType == 'bool' or valueType == 'byte' then
      return readByte(addr)
    elseif valueType == 'uint64' or valueType == 'qword' or valueType == 'int64' then
      -- 'int64' MUST be here and not in the int32 default below: there an Int64Property
      -- return -- and an 8-byte EnumProperty -- would fall through to the signed FOUR-byte
      -- read and come back truncated (0x0000000123456789 read as 591751049). The generator
      -- (BakedScriptGenerator.cs `AppendInvokeAndResultHandler`) rewrites only "pointer" -> 'qword' and sends "int64"
      -- here verbatim; UInt64Property maps to "pointer". [RETINT64-2026-08-24]
      --
      -- No sign fixing is needed, and that is a property of the WIDTH, not an oversight:
      -- Lua integers are 64-bit two's complement, so the eight bytes CE hands back ARE
      -- the signed value already (0xFFFFFFFFFFFFFFFF reads as -1). Contrast the 32-bit
      -- case below, where CE widens 4 bytes into a positive Lua number and the `signed`
      -- flag genuinely changes the result. At 64 bits 'int64' and 'uint64' read the same
      -- bits; only the caller's format specifier (%d vs 0x%X) differs.
      return readQword(addr)
    elseif valueType == 'int16' then
      return readSmallInteger(addr, true)          -- SIGNED
    elseif valueType == 'word' or valueType == 'uint16' then
      return readSmallInteger(addr)                -- unsigned, as asked
    elseif valueType == 'uint32' or valueType == 'dword' then
      return readInteger(addr)                     -- unsigned, as asked
    else
      -- Default: int32, SIGNED.
      --
      -- CE's readInteger/readSmallInteger interpret the bytes as UNSIGNED unless the
      -- second argument is true, so without it a UFunction returning -1 reads back as
      -- 4294967295 (or 65535 for an int16) -- the same reason the mailbox result code
      -- is read signed. The unsigned spellings above serve callers that genuinely want
      -- the raw magnitude.
      return readInteger(addr, true)
    end
  end

  registerLuaFunctionHighlight('readUFunctionReturn')
end

-- ============================================================
-- Public API: freeInvokeStringBuffers
-- ============================================================
if not freeInvokeStringBuffers or _invokeOutdated then

  --- Free every target-process buffer allocated for FString/FUtf8String/
  --- FAnsiString INPUT params by prior invokeUFunction calls.
  ---
  --- UNSAFE if any invoked function retained the string pointer (use-after-
  --- free) -- only call when every such call merely READ the string. The
  --- default is to leak (safe); this is the opt-in cleanup.
  --- @return number freed  Count of buffers released: 0 when CE has another process open than the one they are in.
  function freeInvokeStringBuffers()
    return releaseStringBuffers()
  end

  registerLuaFunctionHighlight('freeInvokeStringBuffers')
end


-- ============================================================
-- One mailbox round trip, with the stale-mailbox guard -- [A1-VERDICT-STALEMB]
-- ============================================================
-- Every wrapper that owns the mailbox for one command needs the SAME three things: an entry re-test,
-- a latch when the wait times out, and a release that only fires when the mailbox is ours again.
-- Without the latch the next invokeUFunction sails past its own guard and writes className / funcName /
-- params on top of a command the DLL is still running -- exactly the overwrite invokeUFunction latches
-- against. getOffsetsVerdict is the likeliest to time out: it exists to be asked while the game thread
-- is wedged.
--
-- `prepare(mb)` writes the command's operands before the trigger; the status clear and the CMD write
-- (LAST, it is what triggers the DLL) are here so no wrapper can forget the order.
--- @return number result  the mailbox's signed result code
--- @return number mb      the mailbox address, so the caller can read paramsData
local function simpleMailboxCall(cmd, prepare)
  -- The latch clears itself once the DLL says it is done -- ask it, rather than holding a Lua-local
  -- boolean for the rest of the session (the shape invokeUFunction uses).
  -- [R7-S3] cmd IDLE releases it whatever the status (a re-inject's memset leaves status 0), and so does an
  -- unreadable mailbox.
  if _ue5_invoke_busy and _ue5_invoke_stale_mb then
    local cmd_ = readInteger(_ue5_invoke_stale_mb + OFF_CMD)
    if cmd_ == nil or cmd_ == CMD_IDLE then
      _ue5_invoke_busy, _ue5_invoke_stale_mb = false, nil
    end
  end
  if _ue5_invoke_busy then
    if _ue5_invoke_stale_mb then
      error('[ue5_invoke] the previous mailbox call timed out and the DLL is STILL holding the ' ..
            'mailbox -- sending now would overwrite a command that is mid-flight. Wait for the game ' ..
            'thread to come back (this clears itself once the DLL reports done), or re-inject.')
    end
    error('[ue5_invoke] busy -- another mailbox call is mid-flight')
  end

  _ue5_invoke_busy = true
  local latched = false
  local pok, res, mb_out, cur_out = pcall(function()
    local mb, cur = findMailbox()
    if not waitIdle(mb) then error(MAILBOX_BUSY, 0) end
    if prepare then prepare(mb) end
    writeByte(mb + OFF_ERR, 0)            -- the DLL only writes errorMsg on a failure
    writeInteger(mb + OFF_STATUS, 0)      -- clear status
    writeInteger(mb + OFF_CMD, cmd)       -- trigger (write LAST)
    local ok_w, err_w = waitDone(mb, DEFAULT_TIMEOUT_MS)
    if not ok_w then
      -- The DLL may still own the mailbox. Latch BEFORE raising, so the release below leaves the guard
      -- up and the next caller is refused instead of corrupting an in-flight command.
      _ue5_invoke_stale_mb = mb
      latched = true
      error(err_w)
    end
    return readInteger(mb + OFF_RESULT, true), mb, cur   -- signed: result codes are negative
  end)
  if not latched then
    _ue5_invoke_busy = false
  end
  if not pok then error(tostring(res)) end
  return res, mb_out, cur_out   -- the result, the mailbox, and the DLL's own contract
end

-- ============================================================
-- Public API: Debug Camera robust force on/off
-- ============================================================
-- Goes through the SAME single-slot mailbox as invokeUFunction (the
-- proven CE<->DLL channel) -- NOT executeCodeEx, which doesn't reliably
-- return the export's int result (observed: state=nil). The DLL handler
-- (CMD_SET_DEBUG_CAMERA=7) owns the whole toggle + controller-swap
-- fallback, so the UI (pipe) and CE Lua (here) share one implementation.
-- Every state code is listed in setDebugCamera's @return below. -5 = the toggle
-- is QUEUED: the game thread did not answer in time. A queued ON will run when the game
-- thread is free, so do not re-send it [W3-DEBUGCAM-QUEUED]. A queued OFF does NOT turn
-- the camera off on stock UE 4.18-5.7, so the camera stays on: untick / Force OFF again
-- once the game responds. [DEBUGCAM-QUEUED-OFF-NOESCALATE]
if not setDebugCamera or _invokeOutdated then

  local CMD_SET_DEBUG_CAMERA = 7

  -- req: 0 = OFF, 1 = ON, 2 = query (read state, no change).
  -- Reuses the file-local mailbox helpers + the shared stale-mailbox guard (simpleMailboxCall).
  local function dbgCamMailbox(req)
    -- The state, then [INVOKE-NONSTATIC-ON-CDO] 'template' when the DLL (contract 7+) says the toggle targets the
    -- CheatManager's class default object -- no live CheatManager, where it does nothing. A caller that takes one
    -- value still gets the state. A query fires nothing, so it never reads the word.
    local state, mb, cur = simpleMailboxCall(CMD_SET_DEBUG_CAMERA, function(mb)
      writeQword(mb + OFF_INSTANCE, req)   -- 0x010: request (0/1/2)
    end)
    local warn = nil
    if req ~= 2 and (tonumber(cur) or 0) >= MAILBOX_CONTRACT_INVOKE_OUT then
      local outFlags = readInteger(mb + OFF_OUT_FLAGS) or 0
      if outFlags % (2 * INV_OUT_NONSTATIC_ON_TEMPLATE) >= INV_OUT_NONSTATIC_ON_TEMPLATE then warn = 'template' end
    end
    return state, warn
  end

  --- Force Debug Camera ON (enable ~= 0) or OFF. Idempotent.
  --- @param enable number|boolean
  --- @return number state  1=ON, 0=OFF, -1=error, -5=toggle queued (an ON will run: do not re-send;
  ---                       an OFF leaves the camera on, stock UE 4.18-5.7: send it again once the game responds),
  ---                       -6=not sent (an earlier toggle of the other direction is still queued: send it again once
  ---                       the game responds), -17=an ON not sent: no CheatManager is live, and the toggle does
  ---                       nothing on its class default object [DEBUGCAM-FORCEON-CDO]
  --- @return string|nil warn  'template' when the toggle this call sent targets the CheatManager's class default
  ---                       object (no live CheatManager), where it does nothing -- only a DLL with
  ---                       [INVOKE-NONSTATIC-ON-CDO] but not [DEBUGCAM-FORCEON-CDO] sends that toggle; a newer one
  ---                       answers -17. nil for a re-send answered by a toggle already
  ---                       queued, nil otherwise, and nil from an older DLL
  function setDebugCamera(enable)
    return dbgCamMailbox((enable and enable ~= 0) and 1 or 0)
  end
  registerLuaFunctionHighlight('setDebugCamera')

  --- Read the live Debug Camera state without changing it.
  --- @return number state  1=ON, 0=OFF, -1=unknown
  function getDebugCameraState()
    local ok, state = pcall(dbgCamMailbox, 2)
    return ok and state or -1
  end
  registerLuaFunctionHighlight('getDebugCameraState')

end

-- ============================================================
-- Offsets verdict (CMD_OFFSETS_VERDICT) -- [W5-OFFSETS-MAILBOX]
-- ============================================================
-- Every CE structure ue5_dissect.lua builds comes from the DLL's DynOff offsets, so a script that
-- cannot ask whether those were MEASURED is building on fallbacks without knowing it.
--- @return boolean measured, string reason  reason is '' when measured, else e.g. 'probe-not-run'
--- A DLL older than contract 5 does not know the command and answers "Unknown command" (result -1):
--- reported as false, 'dll-too-old' -- never as measured. That is why this file still bakes
--- UE5_SCRIPT_CONTRACT = 1: refusing to load against an older DLL would be the worse trade.
--- [A1-VERDICT-STALEMB] On such a DLL the command is not init-exempt either, so an UNINITIALISED one
--- answers -10 ("DLL not initialized") first -- reported as 'dll-not-initialised', because telling the
--- user to update a current DLL is the wrong instruction.
if not getOffsetsVerdict or _invokeOutdated then

  function getOffsetsVerdict()
    local code, mb = simpleMailboxCall(CMD_OFFSETS_VERDICT)
    -- [A1-VERDICT-STALEMB] -1 and -10 are DIFFERENT answers and only one of them is about age:
    -- -1 is "Unknown command" (a DLL older than contract 5), -10 is "DLL not initialized" (the right
    -- DLL, no scan yet -- and on a pre-5 DLL this command is not init-exempt, so it is the answer that
    -- arrives first). Reporting both as 'dll-too-old' would tell the user to update a DLL that is current.
    if code == -10 then return false, 'dll-not-initialised' end
    if code < 0 then return false, 'dll-too-old' end
    return code == 1, readString(mb + OFF_PARAMS, 127, false) or ''
  end
  registerLuaFunctionHighlight('getOffsetsVerdict')

end

-- ============================================================
-- Sentinel (visible in CE Lua engine after first load)
-- ============================================================
-- Gated on UE5_DEBUG so loading the helper does not pop the Lua Engine window
-- over Cheat Engine. Set UE5_DEBUG=1 in CE's Lua console to see the load banner.
if (UE5_DEBUG or 0) ~= 0 then
  print(string.format('[*] ue5_invoke_helper.lua v%s loaded',
                      UE5_INVOKE_HELPER_VERSION))
end
