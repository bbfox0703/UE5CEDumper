--[[
  invoke_helper_test.lua
  UE5CEDumper -- executable tests for scripts/ue5_invoke_helper.lua

  WHY THIS EXISTS
    The cases here sit on one path: the mailbox round-trip that CE Lua uses to
    call a UFunction in the game. Each is a state the C# suite cannot reach -- it
    can only assert on this file's SOURCE TEXT -- and several are about what gets
    STAMPED INTO A LIVE GAME'S parameter buffer, which is the last place to be
    guessing.

    This harness models the mailbox as plain Lua tables, stubs the CE globals the
    helper touches, and installs a fake "DLL" the test drives: it can answer
    immediately, never pick the command up, take it and wedge, or fail with a
    message. The helper's real functions then run against it.

  RUNNING IT
      out/ce_lua53/lua53ce.exe scripts/tests/invoke_helper_test.lua
    Exit 0 = all pass, 1 = a failure (with the case named).

  THE TRAP THAT SHAPES THIS FILE
    ue5_invoke_helper.lua defines GLOBALS behind `if not invokeUFunction then`
    re-declaration guards, so a second load is a NO-OP -- a rig cannot reload
    between cases to get a clean slate. State is reset by hand instead
    (resetWorld clears _ue5_invoke_busy and _ue5_invoke_str_bufs). It also means
    writeParams / writeFStringInline / writeBakedParams / waitDone are file-LOCALS
    and unreachable from here: everything is driven through invokeUFunction, which
    is what a user actually calls anyway.

  DELIBERATELY NOT WIRED INTO build.ps1 OR CI
    Same reasoning as its two siblings -- a standalone `lua` is not a declared
    dependency, and a test step that silently skips when its tool is missing
    reads as a pass that ran nothing.
]]

local HELPER = (arg and arg[0] or ''):gsub('[^/\\]*$', '') .. '../ue5_invoke_helper.lua'

-- ============================================================
-- Mailbox model
-- ============================================================
local MB        = 0x10000000        -- fake g_invokeMailbox base
local CONTRACT  = 0x20000000        -- fake g_mailboxContract base
local CONTRACT_MAGIC = 1127564629

local OFF_CMD, OFF_STATUS, OFF_RESULT = 0x000, 0x004, 0x008
local OFF_CLASS, OFF_FUNC, OFF_ERR, OFF_PARAMS = 0x028, 0x128, 0x228, 0x328
local PARAMS_BYTES = 1024           -- sizeof(MailboxData::paramsData), Mimic.h

local I32, U64, BYTES, STR   -- int32 / qword / byte / string stores, by address
local ALLOCS, ALLOC_NEXT, ALLOC_FAIL
local PRINTS, TICK
local PID, FREED            -- the process CE has open; every address passed to deAlloc
local DLL                   -- function(cmd) -> called when CE writes OFF_CMD

local function resetWorld()
  I32, U64, BYTES, STR = {}, {}, {}, {}
  ALLOCS, ALLOC_NEXT, ALLOC_FAIL = {}, 0x50000, false
  PRINTS, TICK = {}, 0
  PID, FREED = 1000, {}
  -- The helper's own globals. The re-declaration guards mean the chunk cannot be
  -- reloaded, so these are reset by hand -- missing one leaks state between cases.
  _ue5_invoke_busy = false
  _ue5_invoke_stale_mb = nil   -- [R7-S3] the latch is shared session state too: one case's timeout must not leak
  _ue5_invoke_str_bufs = {}
  -- A live DLL: takes the command and answers success immediately.
  DLL = function() I32[MB + OFF_RESULT] = 0; I32[MB + OFF_STATUS] = 1 end
  -- Contract block: magic, current, min.
  I32[CONTRACT + 0x00] = CONTRACT_MAGIC
  I32[CONTRACT + 0x04] = 2
  I32[CONTRACT + 0x08] = 1
end

-- ============================================================
-- Cheat Engine stubs
-- ============================================================
local SYMBOLS = {}

function getAddressSafe(name)
  return SYMBOLS[name]
end

function readInteger(a, signed)
  local v = I32[a]
  if v == nil then return nil end
  -- CE reads 4 bytes; `signed` selects the interpretation. Modelling BOTH arms is
  -- the point of AA20 -- a stub that always returned the signed value would make
  -- the unsigned bug invisible.
  if signed then
    if v >= 0x80000000 then return v - 0x100000000 end
    return v
  end
  if v < 0 then return v + 0x100000000 end
  return v
end

function readSmallInteger(a, signed)
  local v = I32[a]
  if v == nil then return nil end
  if signed then
    if v >= 0x8000 then return v - 0x10000 end
    return v
  end
  if v < 0 then return v + 0x10000 end
  return v
end

function readQword(a)  return U64[a] end
function readFloat(a)  return U64[a] end
function readDouble(a) return U64[a] end
function readByte(a)   return BYTES[a] end
function readString(a)
  -- CE reads bytes until a NUL. The helper clears the error field by writing ONE
  -- zero byte, so a stub that only consulted the string store would report a wiped
  -- message as still present -- and the AA18 cases would fail a correct helper.
  if BYTES[a] == 0 then return '' end
  return STR[a]
end

function writeInteger(a, v)
  I32[a] = v
  if a == MB + OFF_CMD and v ~= 0 and DLL then
    DLL(v)
    if I32[MB + OFF_STATUS] == 1 then I32[MB + OFF_CMD] = 0 end   -- the DLL clears cmd once it is done
  end
end
function writeSmallInteger(a, v) I32[a] = v end
function writeQword(a, v)        U64[a or 0] = v or 0 end
function writeFloat(a, v)        U64[a] = v end
function writeDouble(a, v)       U64[a] = v end
function writeByte(a, v)         BYTES[a] = v end

-- CE does NOT raise on a nil address. lua_toaddress falls through to
-- lua_tointeger for a non-string, and lua_tointeger(nil) is 0, so writeBytesEx
-- happily writes to address 0 (LuaHandler.pas). Modelling that as a raise turns
-- AA14's SILENT SUCCESS into a clean failure and hides the defect the case
-- exists to catch. Same for writeQword's
-- VALUE argument: an explicitly-passed nil occupies a stack slot, so the write
-- proceeds with 0 rather than being skipped.
function writeBytes(a, t)
  local base = a or 0
  for i = 1, #t do BYTES[base + i - 1] = t[i] end
end

-- CE's readBytes(address, count, returnAsTable). The helper reads a packed bool's byte before
-- setting or clearing its bit ([A3-FIRE-STRUCT-BOOLMASK]).
function readBytes(a, n, asTable)
  local t = {}
  for i = 0, (n or 1) - 1 do t[#t + 1] = BYTES[a + i] or 0 end
  if asTable then return t end
  return table.unpack(t)
end

function allocateMemory(size)
  if ALLOC_FAIL then return nil end
  local addr = ALLOC_NEXT
  ALLOC_NEXT = ALLOC_NEXT + size + 0x100
  ALLOCS[addr] = size
  return addr
end
function deAlloc(a) ALLOCS[a] = nil; FREED[#FREED + 1] = a end
function getOpenedProcessID() return PID end

function sleep(_) TICK = TICK + 16 end   -- CE's sleep(1) really measures ~15.5 ms
function processMessages() end
function processMessagesPaintOnly() end
function getTickCount() return TICK end
function registerLuaFunctionHighlight(_) end
function synchronize(f) if type(f) == 'function' then f() end end

local realPrint = print
function print(s) PRINTS[#PRINTS + 1] = tostring(s) end

-- ============================================================
-- Assertions
-- ============================================================
local failures, checks = 0, 0

local function check(cond, label, detail)
  checks = checks + 1
  if not cond then
    failures = failures + 1
    realPrint(string.format('  FAIL  %s%s', label,
      detail and ('\n        ' .. tostring(detail)) or ''))
  end
end

local function eq(got, want, label)
  check(got == want, label, string.format('got %s, want %s', tostring(got), tostring(want)))
end

local function contains(hay, needle, label)
  check(type(hay) == 'string' and hay:find(needle, 1, true) ~= nil, label,
        string.format('%q does not contain %q', tostring(hay), needle))
end

local function case(name) realPrint('- ' .. name) end

-- ============================================================
-- Load the helper (globals; no return value -- see the header)
-- ============================================================
resetWorld()
SYMBOLS['g_invokeMailbox']    = MB
SYMBOLS['g_mailboxContract']  = CONTRACT

local chunk, err = loadfile(HELPER)
if not chunk then realPrint('cannot load ue5_invoke_helper.lua: ' .. tostring(err)); os.exit(1) end
chunk()
if type(invokeUFunction) ~= 'function' then
  realPrint('ue5_invoke_helper.lua did not define invokeUFunction'); os.exit(1)
end

--- Count non-zero bytes in the params region, [from, to).
local function nonZeroParams(from, to)
  local n = 0
  for i = from, to - 1 do
    local b = BYTES[MB + OFF_PARAMS + i]
    if b ~= nil and b ~= 0 then n = n + 1 end
  end
  return n
end

--- Fill the params region with a recognisable pattern, as a previous command would.
local function dirtyParams()
  for i = 0, PARAMS_BYTES - 1 do BYTES[MB + OFF_PARAMS + i] = 0xAB end
end

-- ============================================================
-- Baseline
-- ============================================================

case('happy path: a simple int32 param invoke succeeds')
do
  resetWorld()
  local ok, e = invokeUFunction('PlayerCharacter', 'AddMoney', 8,
                                { { name = 'amount', type = 'int32', offset = 0, value = 1000 } })
  eq(ok, true, 'the invoke reports success')
  eq(e, nil, 'and no error')
  eq(I32[MB + OFF_PARAMS], 1000, 'the param landed at offset 0')
  eq(_ue5_invoke_busy, false, 'the busy flag is released')
end

-- ============================================================
-- AA14 / AA15 -- a failed allocateMemory must not ship a null FString
-- ============================================================

case('AA14: a failed allocateMemory refuses the invoke instead of shipping Data=nullptr')
do
  -- The params buffer holds the FString BY VALUE: { CharT* Data; int32 Num; int32 Max }.
  -- With allocateMemory returning nil and nothing checking it, the helper stamped
  -- Data = nil (0) while still writing Num = Max = #s+1 -- an FString claiming n+1
  -- characters at address 0, handed to a live UFunction.
  resetWorld()
  ALLOC_FAIL = true
  local ok, e = invokeUFunction('C', 'F', 16,
                                { { name = 's', type = 'fstring', offset = 0, value = 'hello' } })
  eq(ok, false, 'the invoke is refused')
  contains(e, 'allocate', 'and says the allocation failed')
  -- The decisive assertion: no length was published for a buffer that does not exist.
  eq(I32[MB + OFF_PARAMS + 8], nil, 'ArrayNum was never written')
  eq(U64[MB + OFF_PARAMS], nil, 'Data was never written')
  eq(_ue5_invoke_busy, false, 'and the busy flag is still released')
end

case('AA14: the same holds for the narrow (FUtf8String / FAnsiString) branch')
do
  resetWorld()
  ALLOC_FAIL = true
  local ok, e = invokeUFunction('C', 'F', 16,
                                { { name = 's', type = 'fstringn', offset = 0, value = 'hi' } })
  eq(ok, false, 'refused')
  contains(e, 'allocate', 'names the allocation')
  eq(I32[MB + OFF_PARAMS + 8], nil, 'ArrayNum was never written')
end

case('AA14: a SUCCESSFUL string param still writes Data / Num / Max')
do
  resetWorld()
  local ok = invokeUFunction('C', 'F', 16,
                             { { name = 's', type = 'fstring', offset = 0, value = 'hi' } })
  eq(ok, true, 'succeeds')
  check(U64[MB + OFF_PARAMS] ~= nil and U64[MB + OFF_PARAMS] ~= 0, 'Data points somewhere')
  eq(I32[MB + OFF_PARAMS + 8], 3, 'ArrayNum = #s + 1')
  eq(I32[MB + OFF_PARAMS + 12], 3, 'ArrayMax = #s + 1')
end

-- ============================================================
-- A wide string is UTF-16: one character of text is not one byte of UTF-8
-- ============================================================

local function wideBytes(count)
  local at, t = U64[MB + OFF_PARAMS], {}
  for i = 0, count - 1 do t[#t + 1] = string.format('%02X', BYTES[at + i] or -1) end
  return table.concat(t, ' ')
end

case('an fstring of Chinese, accented and beyond-BMP text reaches the game as UTF-16')
do
  for _, c in ipairs({
    { 'hi',               3, '68 00 69 00 00 00' },
    { '\u{6E2C}\u{8A66}', 3, '2C 6E 66 8A 00 00' },          -- two Chinese characters, six UTF-8 bytes
    { '\u{E9}a',          3, 'E9 00 61 00 00 00' },
    { '\u{1F600}',        3, '3D D8 00 DE 00 00' },          -- a surrogate pair: two code units
    { '',                 1, '00 00' },
  }) do
    resetWorld()
    local ok, e = invokeUFunction('C', 'F', 16, { { name = 's', type = 'fstring', offset = 0, value = c[1] } })
    eq(ok, true, c[3] .. ': the invoke runs'); eq(e, nil, c[3] .. ': no error')
    eq(I32[MB + OFF_PARAMS + 8], c[2], c[3] .. ': ArrayNum counts code units')
    eq(I32[MB + OFF_PARAMS + 12], c[2], c[3] .. ': ArrayMax too')
    eq(wideBytes(c[2] * 2), c[3], 'the characters')
    eq(ALLOCS[U64[MB + OFF_PARAMS]], c[2] * 2, c[3] .. ': the buffer holds them and the null')
  end
end

case('an fstring that is not UTF-8 is refused, and an fstringn still passes its bytes through')
do
  for _, bad in ipairs({ '\xB4\xFA', '\xED\xA0\x80' }) do      -- Big5 bytes; a lone surrogate
    resetWorld()
    local ok, e = invokeUFunction('C', 'F', 16, { { name = 's', type = 'fstring', offset = 0, value = bad } })
    eq(ok, false, 'refused')
    contains(e, 'UTF-8', 'and says why')
    eq(U64[MB + OFF_PARAMS], nil, 'nothing was written')
  end
  resetWorld()
  eq(invokeUFunction('C', 'F', 16, { { name = 's', type = 'fstringn', offset = 0, value = '\u{E9}' } }), true, 'runs')
  eq(I32[MB + OFF_PARAMS + 8], 3, 'two UTF-8 bytes and the null')
end

-- ============================================================
-- String buffers belong to the process they were allocated in
-- ============================================================

local STRING_PARAM = { { name = 's', type = 'fstring', offset = 0, value = 'hi' } }

case('the next invoke frees the previous string buffer in the same process, and never in another one')
do
  resetWorld()
  invokeUFunction('C', 'F', 16, STRING_PARAM)
  local first = U64[MB + OFF_PARAMS]
  invokeUFunction('C', 'F', 16, STRING_PARAM)
  eq(#FREED, 1, 'control: same process, freed'); eq(FREED[1], first, 'control: the previous buffer')
  FREED, PID = {}, 2000                       -- the game restarted; CE is attached to the new process
  eq(invokeUFunction('C', 'F', 16, STRING_PARAM), true, 'the invoke runs')
  eq(#FREED, 0, 'an address of the old process is not freed in the new one')
  invokeUFunction('C', 'F', 16, STRING_PARAM)
  eq(#FREED, 1, 'the new process\'s own buffer is freed as before')
end

case('freeInvokeStringBuffers frees nothing after the process changed')
do
  resetWorld()
  invokeUFunction('C', 'F', 16, STRING_PARAM)
  PID = 2000
  eq(freeInvokeStringBuffers(), 0, 'none released'); eq(#FREED, 0, 'no deAlloc')
  PID = 1000
  eq(freeInvokeStringBuffers(), 0, 'and the list was dropped')
  invokeUFunction('C', 'F', 16, STRING_PARAM)
  eq(freeInvokeStringBuffers(), 1, 'control: the same process releases its buffer')
end

-- ============================================================
-- AA16 -- param-type tokens the C# generator can emit
-- ============================================================

case('AA16: the tokens BakedScriptGenerator emits do not abort the whole invoke')
do
  -- MapToHelperType can emit ftext / tarray / tmap / tset / delegate. If
  -- writeParams rejects one of them, the error propagates out of
  -- writeBakedParams and the ENTIRE invoke is refused, so a UFunction with (say)
  -- one TArray input cannot be called at all from an exported script.
  for _, t in ipairs({ 'tarray', 'tmap', 'tset', 'delegate' }) do
    resetWorld()
    local ok, e = invokeUFunction('C', 'F', 32,
                                  { { name = 'p', type = t, offset = 0, size = 16, value = 0 },
                                    { name = 'n', type = 'int32', offset = 16, value = 7 } })
    eq(ok, true, t .. ': the invoke still runs')
    eq(e, nil, t .. ': with no error')
    eq(I32[MB + OFF_PARAMS + 16], 7, t .. ': the following scalar param still lands')
  end
end

case('AA16: an empty container param is left as all-zero bytes, which IS its empty value')
do
  resetWorld()
  dirtyParams()
  local ok = invokeUFunction('C', 'F', 16,
                             { { name = 'arr', type = 'tarray', offset = 0, size = 16, value = 0 } })
  eq(ok, true, 'runs')
  eq(nonZeroParams(0, 16), 0, 'the TArray region is zeroed: {Data=null, Num=0, Max=0}')
end

case('AA16: ftext is REFUSED, and says why')
do
  -- Deliberately not treated like the containers. An all-zero FText is not an
  -- empty FText -- its text-data pointer is null, and a callee that reads it can
  -- crash -- so silently zeroing it would be worse than refusing.
  resetWorld()
  local ok, e = invokeUFunction('C', 'F', 24,
                                { { name = 't', type = 'ftext', offset = 0, size = 24, value = 0 } })
  eq(ok, false, 'refused')
  contains(e, 'ftext', 'the message names the type')
  -- [FTEXT-REFUSAL-OVERCLAIM] the reason says what a run cannot falsify
  check(type(e) == 'string' and not e:find('crashes the game', 1, true),
        'the message does not claim a certain crash', e)
  contains(e, 'a function that reads it can crash the game', 'the message names the case that does crash')
end

case('AA16: a genuinely unknown token is still refused')
do
  resetWorld()
  local ok, e = invokeUFunction('C', 'F', 8,
                                { { name = 'x', type = 'wat', offset = 0, value = 1 } })
  eq(ok, false, 'refused')
  contains(e, 'wat', 'the message names the token')
end

case('VND584-01: a lazy pointer is refused unless it is 0 -- the answer FIRE and the CE form give')
do
  -- It is found by a GUID nothing here can make. As a 'pointer' token the helper would write the value as an
  -- address, which the engine reads as a weak pair, while FIRE and the CE form refuse the same input.
  resetWorld()
  local ok, e = invokeUFunction('C', 'F', 32,
                                { { name = 'ref', type = 'lazy', offset = 0, size = 32, value = 0x1234 } })
  eq(ok, false, 'a value in a lazy slot is refused')
  contains(e, 'GUID', 'and the message says why')
  resetWorld()
  dirtyParams()
  ok = invokeUFunction('C', 'F', 32,
                       { { name = 'ref', type = 'lazy', offset = 0, size = 32, value = 0 } })
  eq(ok, true, '0 (null) goes through')
  eq(nonZeroParams(0, 32), 0, 'as an all-zero slot')
end

case('ASSETPTR-BAKED-TOKEN: an asset pointer is refused unless it is 0 -- its path is a string this cannot build')
do
  -- UE 4.11-4.17's TAssetPtr: the weak pair, then the path as an FString inside the game. As the int32 default the
  -- helper would write a typed value over the weak index; FIRE and the CE form refuse any value but empty.
  resetWorld()
  local ok, e = invokeUFunction('C', 'F', 32,
                                { { name = 'map', type = 'asset', offset = 0, size = 32, value = 0x1234 } })
  eq(ok, false, 'a value in an asset slot is refused')
  contains(e, 'asset pointer', 'and the message says what it is')
  resetWorld()
  dirtyParams()
  ok = invokeUFunction('C', 'F', 32,
                       { { name = 'map', type = 'asset', offset = 0, size = 32, value = 0 } })
  eq(ok, true, '0 (null) goes through')
  eq(nonZeroParams(0, 32), 0, 'as an all-zero slot')
end

-- ============================================================
-- AA17 -- the params buffer must be zeroed to the DLL's view, not the caller's
-- ============================================================

case('AA17: the WHOLE 1024-byte params buffer is cleared, not just parmsSize')
do
  -- Mimic.cpp `HandleInvoke` passes sizeof(paramsData) == 1024 to UE5_CallProcessEventEx,
  -- so EnqueueInvoke copies all 1024 bytes into the request it owns. Zeroing only
  -- the caller's parmsSize leaves every byte past it holding the PREVIOUS command's
  -- data -- and if that parmsSize is smaller than the UFunction's real ParmsSize
  -- (stale metadata, or a generator that counted only the params it knew), those
  -- stale bytes are read as live parameters.
  resetWorld()
  dirtyParams()
  local ok = invokeUFunction('C', 'F', 8,
                             { { name = 'n', type = 'int32', offset = 0, value = 42 } })
  eq(ok, true, 'runs')
  eq(I32[MB + OFF_PARAMS], 42, 'the real param is there')
  eq(nonZeroParams(8, PARAMS_BYTES), 0, 'every byte past parmsSize is zero')
end

case('AA17: a zero-param invoke still clears the buffer')
do
  resetWorld()
  dirtyParams()
  local ok = invokeUFunction('C', 'F', 0, nil)
  eq(ok, true, 'runs')
  eq(nonZeroParams(0, PARAMS_BYTES), 0, 'nothing stale survives into a no-param call')
end

-- ============================================================
-- AA18 -- a timeout must not report an older command's error
-- ============================================================

case('AA18: a timeout does NOT report the previous command\'s error message')
do
  -- Mimic.cpp `PollingThreadBody` sets status = PROCESSING on pickup and never clears errorMsg;
  -- nothing else zeroes it either. So a timeout branch that reads it presents whatever
  -- the LAST failure left there as this command's reason -- the guessed
  -- diagnosis CLAUDE.md forbids.
  resetWorld()
  STR[MB + OFF_ERR] = 'Instance not found: OldClass'   -- left by an earlier command
  DLL = function() I32[MB + OFF_STATUS] = 2 end        -- takes it, then wedges
  local ok, e = invokeUFunction('C', 'F', 0, nil)
  eq(ok, false, 'the invoke times out')
  contains(e, 'timeout', 'and says so')
  check(not e:find('OldClass', 1, true), 'the stale message is NOT quoted as the reason', e)
end

case('AA18: a FRESH error from this command IS reported')
do
  resetWorld()
  DLL = function()
    STR[MB + OFF_ERR] = 'Function not found: Nope'
    I32[MB + OFF_RESULT] = -3
    I32[MB + OFF_STATUS] = 1
  end
  local ok, e = invokeUFunction('C', 'Nope', 0, nil)
  eq(ok, false, 'reports failure')
  contains(e, 'Nope', 'and carries the DLL\'s own message')
end

case('AA18: the never-picked-up case keeps its own distinct diagnosis')
do
  resetWorld()
  STR[MB + OFF_ERR] = 'stale junk'
  DLL = function() end                                  -- status stays IDLE
  local ok, e = invokeUFunction('C', 'F', 0, nil)
  eq(ok, false, 'times out')
  contains(e, 'never picked this up', 'status IDLE is diagnosed as a stale mailbox address')
end

-- ============================================================
-- AA19 -- the reentrancy flag after a timeout
-- ============================================================

case('AA19: after a TIMEOUT the next invoke is refused -- the DLL still owns the mailbox')
do
  -- Clearing the flag unconditionally, including on the path where the DLL has
  -- taken the command and not finished, lets the next invoke overwrite className /
  -- funcName / params underneath an in-flight ProcessEvent.
  resetWorld()
  DLL = function() I32[MB + OFF_STATUS] = 2 end         -- taken, wedged
  local ok1 = invokeUFunction('C', 'F', 0, nil)
  eq(ok1, false, 'the first invoke times out')

  local ok2, e2 = invokeUFunction('C', 'G', 0, nil)
  eq(ok2, false, 'the second is refused rather than scribbling on the first')
  contains(e2, 'STILL holding the mailbox', 'and says the previous call is unfinished')
  -- The FIRST call stamped 'C'/'F'; the refusal must not have replaced 'F' with 'G'.
  eq(BYTES[MB + OFF_FUNC], string.byte('F'),
     'the in-flight function name was NOT overwritten by the refused call')
end

case('AA19: once the DLL finishes, the next invoke proceeds')
do
  -- The refusal must not be a permanent latch. The DLL publishes its own state, so
  -- the next call asks IT rather than trusting a Lua-local boolean forever.
  resetWorld()
  DLL = function() I32[MB + OFF_STATUS] = 2 end
  eq(invokeUFunction('C', 'F', 0, nil), false, 'first times out')

  -- The DLL completes late: status DONE, cmd back to IDLE.
  I32[MB + OFF_STATUS] = 1
  I32[MB + OFF_CMD] = 0
  DLL = function() I32[MB + OFF_RESULT] = 0; I32[MB + OFF_STATUS] = 1 end

  local ok2, e2 = invokeUFunction('C', 'G', 0, nil)
  eq(ok2, true, 'the next invoke runs')
  eq(e2, nil, 'with no error')
end

case('R7-S3: a latch on a RESET mailbox (re-inject memsets it: status 0, cmd 0) is released')
do
  -- The latch's own message says "re-inject if it never does". A re-inject memsets the mailbox, which then
  -- reads status 0 -- never DONE -- so a DONE-only release test would refuse every later call for the session.
  resetWorld()
  DLL = function() I32[MB + OFF_STATUS] = 2 end
  eq(invokeUFunction('C', 'F', 0, nil), false, 'first times out')
  I32[MB + OFF_STATUS], I32[MB + OFF_CMD] = 0, 0            -- the re-inject's memset
  DLL = function() I32[MB + OFF_RESULT] = 0; I32[MB + OFF_STATUS] = 1 end
  local ok2, e2 = invokeUFunction('C', 'G', 0, nil)
  eq(ok2, true, 'the next invoke runs')
  eq(e2, nil, 'with no error')
end

case('R7-S3: simpleMailboxCall (setDebugCamera) releases a latch on a reset mailbox too')
do
  resetWorld()
  DLL = function() I32[MB + OFF_STATUS] = 2 end
  eq((pcall(setDebugCamera, 1)), false, 'the first call times out (raises)')
  eq(_ue5_invoke_busy, true, 'latched')
  I32[MB + OFF_STATUS], I32[MB + OFF_CMD] = 0, 0
  DLL = function() I32[MB + OFF_RESULT] = 1; I32[MB + OFF_STATUS] = 1 end
  eq((pcall(setDebugCamera, 1)), true, 'the next call runs')
end

case('AA19: a normal SUCCESS still leaves the helper ready for the next call')
do
  resetWorld()
  eq(invokeUFunction('C', 'F', 0, nil), true, 'first succeeds')
  eq(invokeUFunction('C', 'G', 0, nil), true, 'second succeeds')
  eq(_ue5_invoke_busy, false, 'not latched')
end

-- ============================================================
-- AA20 -- signed return decoding
-- ============================================================

case('AA20: an int32 return of -1 reads as -1, not 4294967295')
do
  resetWorld()
  I32[MB + OFF_PARAMS + 8] = -1
  eq(readUFunctionReturn(8, 'int32'), -1, 'int32 is decoded SIGNED')
  eq(readUFunctionReturn(8), -1, 'and so is the default (no type given)')
end

case('AA20: an int16 return of -1 reads as -1')
do
  resetWorld()
  I32[MB + OFF_PARAMS + 4] = -1
  eq(readUFunctionReturn(4, 'int16'), -1, 'int16 is decoded SIGNED')
end

case('AA20: the UNSIGNED spellings still read unsigned')
do
  -- The fix must not make everything signed: 'uint32' / 'word' are distinct
  -- requests, and a caller asking for one wants the raw magnitude.
  resetWorld()
  I32[MB + OFF_PARAMS] = -1
  eq(readUFunctionReturn(0, 'uint32'), 4294967295, 'uint32 stays unsigned')
  eq(readUFunctionReturn(0, 'word'), 65535, 'word stays unsigned')
end

case('AA20: a positive value is unaffected either way')
do
  resetWorld()
  I32[MB + OFF_PARAMS] = 1234
  eq(readUFunctionReturn(0, 'int32'), 1234, 'positive int32')
  eq(readUFunctionReturn(0, 'uint32'), 1234, 'positive uint32')
end

-- ============================================================
-- AA31: the Debug Camera SAMPLE must untick the record on the error path.
--
-- CE compiles each {$lua} block as its own chunk in one shared state; extract the
-- header's sample blocks the way CE's autoassembler splits them (line-EXACT
-- {$LUA}/{$ASM} markers, not a substring search), then RUN the [ENABLE] block.
-- Asserting on the doc's text would be tautological.
-- ============================================================

local function extractSampleBlocks(path)
  local blocks, body = {}, nil
  for line in io.lines(path) do
    local t = line:match('^%s*(.-)%s*$'):upper()
    if t == '{$LUA}' then
      body = {}
    elseif t == '{$ASM}' then
      if body then blocks[#blocks + 1] = table.concat(body, '\n') end
      body = nil
    elseif body then
      body[#body + 1] = line
    end
  end
  return blocks
end

--- Run one block as CE does: its own chunk in the shared state, with syntaxcheck
--- and memrec injected as chunk locals (autoassembler prepends the local + varargs).
local function runAsCeChunk(body, memrec)
  local chunk, e = load('local syntaxcheck,memrec=...\n' .. body, 'ce-block')
  if not chunk then return false, 'compile: ' .. tostring(e) end
  return pcall(chunk, false, memrec)
end

-- CE's TWO-PHASE ACTIVATION, modelled exactly -- without it these cases cannot tell a
-- working untick from a no-op one. `setActive` opens `if state = fActive then exit;`
-- and only assigns `fActive` AFTER autoassemble returns, so an untick INSIDE [ENABLE]
-- silently does nothing and the row ends up ticked. The sample therefore schedules a
-- deferred timer, and the rig has to (1) offer createTimer, (2) tick the record true the
-- way CE does once the chunk returns, and (3) pump. Same model as
-- untick_bailout_test.lua and freeze_helper_test.lua's makeCeRecord.
-- [FREEZEUNTICK-2026-08-20] · pinned by tools/check_ce_untick_placement.py
local TIMERS = {}

function createTimer(_, enabled)
  local t = { Interval = 0, OnTimer = nil, Enabled = enabled or false }
  t.destroy = function() t.destroyed = true end
  TIMERS[#TIMERS + 1] = t
  return t
end

--- A memrec whose Active obeys CE's early-exit, so an immediate untick is a NO-OP here
--- exactly as it is in CE. Unticking a ticked record runs its [DISABLE] block (`disableBody`) and,
--- as CE's setActive does, keeps it ticked when that raises; disableWithoutExecute() unticks
--- without running it. [DBGCAM-ENABLE-BLOCKED-UNTICK-REENTERS-DISABLE]
local function makeCeRecord(disableBody)
  local st = { fActive = false, disables = 0 }
  local rec
  rec = setmetatable({}, {
    __index = function(_, k)
      if k == 'Active' then return st.fActive end
      if k == 'disableWithoutExecute' then return function() st.fActive = false end end
      return nil
    end,
    __newindex = function(_, k, v)
      if k ~= 'Active' then return end
      if v == st.fActive then return end          -- (1) setActive's early exit
      if not v and disableBody then
        st.disables = st.disables + 1
        if not runAsCeChunk(disableBody, rec) then return end   -- a raising [DISABLE] keeps it ticked
      end
      st.fActive = v
    end,
  })
  return rec, st
end

--- Fire every armed timer that has not destroyed itself: what CE's message loop does, after a chunk
--- returns AND inside any modal the chunk opens.
local function pumpTimers()
  for _, t in ipairs(TIMERS) do
    if t.Enabled and t.OnTimer and not t.destroyed then t.OnTimer(t) end
  end
end

--- Run [ENABLE] the way CE really does: chunk first, THEN fActive := true, then let any
--- deferred timer fire.
local function runEnableLikeCe(body, disableBody)
  TIMERS = {}
  local rec, st = makeCeRecord(disableBody)
  local ok, err = runAsCeChunk(body, rec)
  st.fActive = true                                -- (4) CE ticks the record afterwards
  pumpTimers()
  TIMERS = {}                                      -- a later case's modal must not fire this case's timers
  return ok, err, st
end

-- [INVOKE-SAMPLE-UNTICK-BEFORE-MODAL] showMessage is MODAL: its message loop fires the timers, while the chunk is
-- still running and CE has not ticked the record. A timer armed before it lands as a no-op.
function showMessage(s) PRINTS[#PRINTS + 1] = 'showMessage: ' .. tostring(s); pumpTimers() end

case('AA31: the Debug Camera [ENABLE] sample unticks the record when the call returns -1')
do
  resetWorld()
  local sent = 0
  DLL = function() sent = sent + 1; I32[MB + OFF_RESULT] = -1; I32[MB + OFF_STATUS] = 1 end   -- DLL reports error
  local blocks = extractSampleBlocks(HELPER)
  check(#blocks >= 2, 'the header carries the [ENABLE]/[DISABLE] sample', '#blocks=' .. #blocks)
  local ok, err, st = runEnableLikeCe(blocks[1], blocks[2])
  check(ok, 'AA31: the [ENABLE] sample runs without raising', err)
  eq(st.fActive, false, 'AA31: a -1 result unticked the record -- AFTER CE ticked it')
  eq(sent, 1, 'and the untick sent no OFF: the tick applied nothing to undo')
  eq(st.disables, 0, 'the untick did not run [DISABLE]')
end

case('AA31: the sample unticks when the call RAISES (mailbox gone)')
do
  resetWorld()
  SYMBOLS['g_invokeMailbox'] = nil          -- findMailbox raises -> setDebugCamera raises
  local blocks = extractSampleBlocks(HELPER)
  local ok, _, st = runEnableLikeCe(blocks[1], blocks[2])
  check(ok, 'AA31: the sample catches the raise rather than propagating it')
  eq(st.fActive, false, 'AA31: a raised error also unticked the record')
  SYMBOLS['g_invokeMailbox'] = MB           -- restore for later cases
end

case('AA31: a SUCCESSFUL enable (state 1) leaves the record ticked -- the control')
do
  resetWorld()
  DLL = function() I32[MB + OFF_RESULT] = 1; I32[MB + OFF_STATUS] = 1 end     -- camera ON
  local blocks = extractSampleBlocks(HELPER)
  local ok, _, st = runEnableLikeCe(blocks[1], blocks[2])
  check(ok, 'the sample runs')
  eq(st.fActive, true, 'AA31: a real success keeps the record ticked')
end

-- [DEBUGCAM-QUEUED-OFF-NOESCALATE] A queued OFF (-5) does not turn the camera off on stock UE 4.18-5.7, so the
-- [DISABLE] sample must not untick silently over a camera that stays on: it says so UNGATED (print -- an untick puts
-- no modal over the game) and RAISES, because CE's TMemoryRecord.setActive sets fActive only when the script succeeds.
-- The generator's [DISABLE] does the same; a copy-me sample that reports only a failed pcall would not.
case('DEBUGCAM-QUEUED-OFF-NOESCALATE: the [DISABLE] sample raises and says so on a queued OFF (-5)')
do
  resetWorld()
  UE5_DEBUG = nil                            -- a default session: a gated line would be no report at all
  DLL = function() I32[MB + OFF_RESULT] = -5; I32[MB + OFF_STATUS] = 1 end   -- the toggle timed out, stays queued
  local blocks = extractSampleBlocks(HELPER)
  local ok = runAsCeChunk(blocks[2], makeCeRecord())
  eq(ok, false, 'the [DISABLE] sample raises, so CE keeps the record ticked over a camera still on')
  local said = table.concat(PRINTS, '\n')
  contains(said, 'did not complete', 'and the reason is printed ungated')
  check(not said:find('showMessage', 1, true), 'no modal on an untick', said)
end

-- [DBGCAM-OFF-OVER-QUEUED-ON] -6: an earlier toggle of the OTHER direction is still queued, so this one sent nothing.
-- An untick there must not untick silently: the queued ON will still turn the camera on.
case('DBGCAM-OFF-OVER-QUEUED-ON: the [DISABLE] sample raises and says so when the OFF was not sent (-6)')
do
  resetWorld()
  UE5_DEBUG = nil
  DLL = function() I32[MB + OFF_RESULT] = -6; I32[MB + OFF_STATUS] = 1 end   -- an earlier ON is still queued
  local blocks = extractSampleBlocks(HELPER)
  local ok = runAsCeChunk(blocks[2], makeCeRecord())
  eq(ok, false, 'the [DISABLE] sample raises, so CE keeps the record ticked')
  local said = table.concat(PRINTS, '\n')
  contains(said, 'not sent', 'and says the OFF was not sent, ungated')
  check(not said:find('showMessage', 1, true), 'no modal on an untick', said)
end

case('DBGCAM-OFF-OVER-QUEUED-ON: the [ENABLE] sample unticks and says why when the ON was not sent (-6)')
do
  resetWorld()
  local sent = 0
  DLL = function() sent = sent + 1; I32[MB + OFF_RESULT] = -6; I32[MB + OFF_STATUS] = 1 end   -- an OFF is queued
  local blocks = extractSampleBlocks(HELPER)
  local ok, err, st = runEnableLikeCe(blocks[1], blocks[2])
  check(ok, 'the sample runs', err)
  eq(st.fActive, false, 'nothing was sent, so the record is unticked')
  -- [DBGCAM-ENABLE-BLOCKED-UNTICK-REENTERS-DISABLE] An untick that ran [DISABLE] sent an OFF over the queued one; the DLL
  -- answered -5 and [DISABLE] raised, so the record stayed ticked after "tick again".
  eq(sent, 1, 'the untick sent no OFF')
  eq(st.disables, 0, 'the untick did not run [DISABLE]')
  contains(table.concat(PRINTS, '\n'), 'not sent', 'and the message says the ON was not sent')
end

case('DEBUGCAM-FORCEON-CDO: the [ENABLE] sample unticks and says why when the ON was refused (-17)')
do
  resetWorld()
  local sent = 0
  DLL = function() sent = sent + 1; I32[MB + OFF_RESULT] = -17; I32[MB + OFF_STATUS] = 1 end   -- no live CheatManager
  local blocks = extractSampleBlocks(HELPER)
  local ok, err, st = runEnableLikeCe(blocks[1], blocks[2])
  check(ok, 'the sample runs', err)
  eq(st.fActive, false, 'nothing was applied, so the record is unticked')
  eq(sent, 1, 'the untick sent no OFF')
  eq(st.disables, 0, 'the untick did not run [DISABLE]')
  local msg = table.concat(PRINTS, '\n')
  contains(msg, 'no live CheatManager', 'and the message names the refusal')
  check(not msg:find('returned state', 1, true), 'not the generic fallback', msg)
end

case('DEBUGCAM-QUEUED-OFF-NOESCALATE: a completed OFF (state 0) unticks cleanly and quietly -- the control')
do
  resetWorld()
  UE5_DEBUG = nil
  DLL = function() I32[MB + OFF_RESULT] = 0; I32[MB + OFF_STATUS] = 1 end    -- camera OFF
  local blocks = extractSampleBlocks(HELPER)
  local ok, err = runAsCeChunk(blocks[2], makeCeRecord())
  check(ok, 'a completed OFF does not raise', err)
  eq(#PRINTS, 0, 'and prints nothing')
end

-- ============================================================
-- AA32: FString buffers are reclaimed on the next invoke (bounded, not unbounded).
-- ============================================================

local function liveAllocs()
  local n = 0; for _ in pairs(ALLOCS) do n = n + 1 end; return n
end

case('AA32: string-param buffers are reclaimed on the next invoke, not accumulated')
do
  resetWorld()
  invokeUFunction('C', 'F', 16, { { name = 's', type = 'fstring', offset = 0, value = 'hello' } })
  eq(liveAllocs(), 1, 'one string buffer live after the first invoke')
  invokeUFunction('C', 'F', 16, { { name = 's', type = 'fstring', offset = 0, value = 'world' } })
  eq(liveAllocs(), 1, 'still one -- the previous buffer was reclaimed, not accumulated')
  for _ = 1, 10 do
    invokeUFunction('C', 'F', 16, { { name = 's', type = 'fstring', offset = 0, value = 'x' } })
  end
  check(liveAllocs() <= 1, 'AA32: bounded across many invokes', liveAllocs())
end

case('AA32: a subsequent NON-string invoke also reclaims the prior string buffer')
do
  resetWorld()
  invokeUFunction('C', 'F', 16, { { name = 's', type = 'fstring', offset = 0, value = 'hi' } })
  eq(liveAllocs(), 1, 'one buffer after the string invoke')
  invokeUFunction('C', 'G', 8, { { name = 'n', type = 'int32', offset = 0, value = 1 } })
  eq(liveAllocs(), 0, 'AA32: the next invoke reclaimed it even though it had no strings')
end

case('AA32: the opt-in freeInvokeStringBuffers() still frees the current set')
do
  resetWorld()
  invokeUFunction('C', 'F', 16, { { name = 's', type = 'fstring', offset = 0, value = 'hi' } })
  eq(liveAllocs(), 1, 'one buffer live')
  eq(freeInvokeStringBuffers(), 1, 'AA32: the manual free still reports one released')
  eq(liveAllocs(), 0, 'and it is gone')
end

-- ============================================================
-- [INVOKE-QUEUED-STRING-FREED-2026-12-30] a call that is still queued keeps its string buffers
-- ============================================================

local function stringCall(f, text)
  return invokeUFunction('C', f, 16, { { name = 's', type = 'fstring', offset = 0, value = text } })
end

case('INVOKE-QUEUED-STRING-FREED: result -5 leaves the call queued, so nothing may free its string')
do
  resetWorld()
  DLL = function() I32[MB + OFF_RESULT] = -5; I32[MB + OFF_STATUS] = 1 end
  eq((stringCall('F', 'hello')), false, 'the queued call reports its failure')
  eq(liveAllocs(), 1, 'its buffer is live')
  eq(freeInvokeStringBuffers(), 0, 'the manual free leaves it')
  DLL = function() I32[MB + OFF_RESULT] = 0; I32[MB + OFF_STATUS] = 1 end
  eq((stringCall('G', 'world')), true, 'the next call runs')
  eq(#FREED, 0, 'and frees nothing the queued call will read')
  eq((stringCall('H', 'again')), true, 'a third call runs')
  eq(#FREED, 1, 'a finished call is still reclaimed')
end

case('INVOKE-QUEUED-STRING-FREED: a wait that ran out in Lua keeps the buffer too, the DLL can still end with -5')
do
  resetWorld()
  DLL = function() I32[MB + OFF_STATUS] = 2 end
  eq((stringCall('F', 'hello')), false, 'times out')
  I32[MB + OFF_STATUS], I32[MB + OFF_CMD] = 1, 0
  DLL = function() I32[MB + OFF_RESULT] = 0; I32[MB + OFF_STATUS] = 1 end
  eq((stringCall('G', 'world')), true, 'the next call runs')
  eq(#FREED, 0, 'and frees nothing')
end

case('INVOKE-QUEUED-STRING-FREED: any other failure is over, and its buffer is reclaimed -- the control')
do
  resetWorld()
  DLL = function() I32[MB + OFF_RESULT] = -3; I32[MB + OFF_STATUS] = 1 end
  stringCall('F', 'hello')
  DLL = function() I32[MB + OFF_RESULT] = 0; I32[MB + OFF_STATUS] = 1 end
  stringCall('G', 'world')
  eq(#FREED, 1, 'reclaimed')
end

-- ============================================================
-- [INVOKE-BUSY-MAILBOX-2026-12-30] a command another script left running is not overwritten
-- ============================================================

case('INVOKE-BUSY-MAILBOX: a mailbox that stays busy is refused, and nothing is written into it')
do
  resetWorld()
  I32[MB + OFF_CMD], I32[MB + OFF_STATUS] = 8, 2
  BYTES[MB + OFF_FUNC], BYTES[MB + OFF_PARAMS] = 0x55, 0x66
  local sent = false
  DLL = function() sent = true end
  local ok, e = invokeUFunction('C', 'F', 0, nil)
  eq(ok, false, 'refused')
  contains(e, 'busy', 'and says why')
  eq(sent, false, 'no command was sent')
  eq(BYTES[MB + OFF_FUNC], 0x55, 'the function name of the running command stands')
  eq(BYTES[MB + OFF_PARAMS], 0x66, 'and so do its params')
  eq(I32[MB + OFF_CMD], 8, 'and the command itself')
  check(TICK < 5000, 'the wait is bounded', TICK)
  eq(_ue5_invoke_busy, false, 'the refusal latches nothing')
  local ok2, e2 = pcall(setDebugCamera, 1)
  eq(ok2, false, 'setDebugCamera is refused as well')
  contains(tostring(e2), 'busy', 'for the same reason')
  eq(sent, false, 'and sends nothing')
  eq(_ue5_invoke_busy, false, 'and latches nothing')
end

case('INVOKE-BUSY-MAILBOX: a command that ends during the wait lets the call through')
do
  resetWorld()
  I32[MB + OFF_CMD], I32[MB + OFF_STATUS] = 8, 2
  local pump = processMessagesPaintOnly
  processMessagesPaintOnly = function() if TICK > 100 then I32[MB + OFF_CMD] = 0 end end
  DLL = function() I32[MB + OFF_RESULT] = 0; I32[MB + OFF_STATUS] = 1 end
  local ok, e = invokeUFunction('C', 'F', 0, nil)
  processMessagesPaintOnly = pump
  eq(ok, true, 'runs')
  eq(e, nil, 'with no error')
end

-- ============================================================
-- AA33: a param write must not run past the params region / mailbox.
-- ============================================================

case('AA33: an int32 whose offset+width overruns the region is refused')
do
  resetWorld()
  local ok, e = invokeUFunction('C', 'F', 16, { { name = 'n', type = 'int32', offset = 14, value = 7 } })
  eq(ok, false, 'AA33: refused (14 + 4 > 16)')
  contains(e, 'params region', 'AA33: and says why')
  eq(I32[MB + OFF_PARAMS + 14], nil, 'AA33: nothing was written out of bounds')
end

case('AA33: an in-bounds param at the exact region edge still writes -- the control')
do
  resetWorld()
  local ok = invokeUFunction('C', 'F', 16, { { name = 'n', type = 'int32', offset = 12, value = 7 } })
  eq(ok, true, 'AA33: 12 + 4 = 16 fits')
  eq(I32[MB + OFF_PARAMS + 12], 7, 'AA33: and it landed')
end

case('AA33: an fstring whose 16-byte struct would overrun is refused (past the mailbox)')
do
  resetWorld()
  local ok = invokeUFunction('C', 'F', 1024,
                             { { name = 's', type = 'fstring', offset = 1016, value = 'hi' } })
  eq(ok, false, 'AA33: 1016 + 16 = 1032 > 1024 -> refused before writing past OFF_PARAMS+1024')
end

-- ============================================================
-- AA34: a MISSING string param must not become the literal "0".
-- ============================================================

case('AA34: a missing fstring value is an empty FString, not the literal "0"')
do
  resetWorld()
  local ok = invokeUFunction('C', 'F', 16, { { name = 's', type = 'fstring', offset = 0 } })  -- no value
  eq(ok, true, 'runs')
  eq(I32[MB + OFF_PARAMS + 8], 1, 'AA34: ArrayNum = 1 (empty + null), NOT 2 ("0" + null)')
  local dataPtr = U64[MB + OFF_PARAMS]
  check(dataPtr ~= nil and dataPtr ~= 0, 'Data points at a buffer')
  eq(BYTES[dataPtr], 0, 'AA34: the first char is the null terminator, not "0" (0x30)')
end

case('AA34: a provided string is still written verbatim -- the control')
do
  resetWorld()
  local ok = invokeUFunction('C', 'F', 16, { { name = 's', type = 'fstring', offset = 0, value = 'Hi' } })
  eq(ok, true, 'runs')
  eq(I32[MB + OFF_PARAMS + 8], 3, 'ArrayNum = #"Hi" + 1')
  local dataPtr = U64[MB + OFF_PARAMS]
  eq(BYTES[dataPtr], string.byte('H'), 'AA34: the real first char survives')
end

-- ============================================================
-- [A3-FIRE-STRUCT-BOOLMASK] packed bools: read-modify-write of ONE bit
-- ============================================================
-- A struct param is flattened into one row per sub-field, so FHitResult's bBlockingHit and
-- bStartPenetrating arrive as two 'bool' rows at the SAME offset. Written as whole bytes, the
-- second zeroed the first (or landed on bit 0) and the invoke still said OK.

case('A3-FIRE-STRUCT-BOOLMASK: two packed bools sharing a byte both survive')
do
  resetWorld()
  local ok = invokeUFunction('C', 'F', 8, {
    { name = 'Hit.bBlockingHit',      type = 'bool', offset = 0, mask = 0x01, value = 1 },
    { name = 'Hit.bStartPenetrating', type = 'bool', offset = 0, mask = 0x02, value = 1 },
  })
  eq(ok, true, 'the invoke reports success')
  eq(BYTES[MB + OFF_PARAMS], 3, 'both bits are set (0x03), not the last write alone')
end

case('A3-FIRE-STRUCT-BOOLMASK: a packed bool set to false clears only its own bit')
do
  resetWorld()
  local ok = invokeUFunction('C', 'F', 8, {
    { name = 'Hit.bBlockingHit',      type = 'bool', offset = 0, mask = 0x01, value = 1 },
    { name = 'Hit.bStartPenetrating', type = 'bool', offset = 0, mask = 0x04, value = 0 },
  })
  eq(ok, true, 'the invoke reports success')
  eq(BYTES[MB + OFF_PARAMS], 1, 'the sibling bit set by the first row survives the second')
end

case('A3-FIRE-STRUCT-BOOLMASK: a bool with no mask keeps the whole-byte write (native / unresolved)')
do
  resetWorld()
  local ok = invokeUFunction('C', 'F', 8, {
    { name = 'bNative', type = 'bool', offset = 0, value = 1 },
  })
  eq(ok, true, 'the invoke reports success')
  eq(BYTES[MB + OFF_PARAMS], 1, 'a native bool is written as 0x01')
end

-- ============================================================
-- R7-X5: an UPDATED helper must take effect on re-load; a same/older one must not.
-- ============================================================
-- The freeze helper's AA30 contract, held here too: with public functions behind bare `if not X then`
-- guards, a CE session that has loaded one copy keeps it however often a newer copy is re-loaded, so a
-- fix in the helper (R7-S3's latch release, say) never reaches a table opened before the update, and a
-- live check needs a fresh CE process per red arm. Versions are DERIVED from
-- the file under test, never typed (the lesson freeze_helper_test.lua's AA30 block records).
local CUR = UE5_INVOKE_HELPER_VERSION
local function bump(v, d)
  local a, b = v:match('^(%d+)%.(%d+)$')
  return string.format('%s.%d', a, tonumber(b) + d)
end
local OLDER, NEWER = bump(CUR, -1), bump(CUR, 1)
local PUBLIC = { 'invokeUFunction', 'readUFunctionReturn', 'freeInvokeStringBuffers', 'setDebugCamera',
                 'getOffsetsVerdict' }

local function plantSentinels()
  local s = {}
  for _, n in ipairs(PUBLIC) do s[n] = function() return 'RESIDENT' end; _G[n] = s[n] end
  return s
end

case('R7-X5: a newer helper REPLACES every public function of a resident older one on re-load')
do
  resetWorld()
  local s = plantSentinels()
  UE5_INVOKE_HELPER_VERSION = OLDER
  assert(loadfile(HELPER))()
  for _, n in ipairs(PUBLIC) do
    check(type(_G[n]) == 'function' and _G[n] ~= s[n], 'R7-X5: the newer helper redefined ' .. n)
  end
  eq(UE5_INVOKE_HELPER_VERSION, CUR, 'R7-X5: and bumped the resident version')
end

case('R7-X5: the SAME version is a no-op -- the resident functions and the shared latch are kept')
do
  resetWorld()
  local s = plantSentinels()
  UE5_INVOKE_HELPER_VERSION = CUR
  _ue5_invoke_busy, _ue5_invoke_stale_mb = true, MB   -- an in-flight call that a re-load must not clear
  assert(loadfile(HELPER))()
  for _, n in ipairs(PUBLIC) do eq(_G[n], s[n], 'R7-X5: same version keeps ' .. n) end
  eq(_ue5_invoke_busy, true, 'R7-X5: and the busy flag')
  eq(_ue5_invoke_stale_mb, MB, 'R7-X5: and the stale-mailbox latch')
end

case('R7-X5: an OLDER file re-added does not downgrade a newer resident helper')
do
  resetWorld()
  local s = plantSentinels()
  UE5_INVOKE_HELPER_VERSION = NEWER
  assert(loadfile(HELPER))()
  for _, n in ipairs(PUBLIC) do eq(_G[n], s[n], 'R7-X5: the newer resident keeps ' .. n) end
  eq(UE5_INVOKE_HELPER_VERSION, NEWER, 'R7-X5: and the resident version is not downgraded')
end

case('R7-X5: the version moved past 1.3, the last one before R7-S3 changed invokeUFunction')
do
  local a, b = CUR:match('^(%d+)%.(%d+)$')
  check(tonumber(a) > 1 or tonumber(b) > 3, 'R7-X5: a 1.3 resident must be replaced by this file, so it cannot be 1.3')
  -- Leave real functions resident for anything that runs after this block.
  for _, n in ipairs(PUBLIC) do _G[n] = nil end
  UE5_INVOKE_HELPER_VERSION = nil
  resetWorld()
  assert(loadfile(HELPER))()
end

-- ============================================================

realPrint(string.format('\n%d checks, %d failure(s)', checks, failures))
os.exit(failures == 0 and 0 or 1)
