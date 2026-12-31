--[[
  pointer_query_owner_test.lua
  UE5CEDumper -- [PTRQUERY-SHARED-BUFFER-2026-12-29] two "Get GameEngine" records in one table share the symbol
  UE_GameEngine: while one of them is ticked it resolves to live memory, and what the script allocated is freed once.

  WHY
    Where no pattern finds &GEngine the script copies the engine's address into a buffer it allocates. The symbol names are
    global, so a second record, or one whose enable fails, must not free the buffer the first one's chain reads.

  WHAT IT RUNS
    fixtures/pointer_query_gameengine.lua.txt: the record PointerQueryScriptGenerator emits, as it is. The C# test
    PointerQueryScriptGeneratorTests.ThePointerQueryFixture_IsWhatTheGeneratorEmits fails when the file is no longer that.

  RUNNING IT
      uv run python tools/verify/ce_lua53_host.py            (runs every suite on CE's own lua53-64.dll)
      out/ce_lua53/lua53ce.exe scripts/tests/pointer_query_owner_test.lua
    Exit 0 = all pass, 1 = a failure.
]]

local HERE = (arg and arg[0] or ''):gsub('[^/\\]*$', '')
local fh = assert(io.open(HERE .. 'fixtures/pointer_query_gameengine.lua.txt', 'rb'))
local raw = fh:read('a'):gsub('\r\n', '\n')
fh:close()
local enableSrc = assert(raw:match('%[ENABLE%]%s*{%$lua}%s*(.-)%s*{%$asm}'), 'no [ENABLE] block')
local disableSrc = assert(raw:match('%[DISABLE%]%s*{%$lua}%s*(.-)%s*{%$asm}'), 'no [DISABLE] block')

local MB, CV, SLOT, ENGINE = 0x10000, 0x20000, 0x7FF600001234, 0x1A0000005000
local SYM, BUF = 'UE_GameEngine', 'UE_GameEngine_buf'

local fails, checks = 0, 0
local function check(name, cond, got)
  checks = checks + 1
  if cond then print('  ok    ' .. name)
  else fails = fails + 1; print('  FAIL  ' .. name .. '   got: ' .. tostring(got)) end
end

-- One Cheat Engine session. `s.slot` / `s.engine` are what the DLL answers (nil = not resolved), `s.pid` the opened game.
local function session()
  local syms = { g_invokeMailbox = MB, g_mailboxContract = CV }
  local s = { slot = nil, engine = ENGINE, pid = 100, live = {}, wrongFrees = 0, said = {} }
  local mem, op, nextAlloc, timers = {}, 0, 0x50000, {}
  local env = setmetatable({}, { __index = _G })
  env.syntaxcheck = false
  env.print = function() end
  env.showMessage = function(m) s.said[#s.said + 1] = m end
  env.getAddressSafe = function(n) return syms[n] end
  env.registerSymbol = function(n, a) syms[n] = a end
  env.unregisterSymbol = function(n) syms[n] = nil end
  env.getOpenedProcessID = function() return s.pid end
  env.allocateMemory = function()
    nextAlloc = nextAlloc + 0x1000
    s.live[nextAlloc] = s.pid
    return nextAlloc
  end
  env.deAlloc = function(a)
    if s.live[a] == s.pid then s.live[a] = nil else s.wrongFrees = s.wrongFrees + 1 end
  end
  env.readInteger = function(a)
    if a == CV then return 1127564629 end      -- the contract block's magic
    if a == CV + 4 then return 999 end         -- newest contract served
    if a == CV + 8 then return 1 end           -- oldest
    if a == MB then return 0 end               -- idle
    if a == MB + 4 then return 1 end           -- status: done
    if a == MB + 8 then return (op == 2 and s.slot or op == 1 and s.engine) and 0 or -1 end
    return 0
  end
  env.readQword = function(a)
    if a == MB + 0x328 then return op == 2 and s.slot or s.engine or 0 end
    return mem[a] or 0
  end
  env.writeInteger = function() end
  env.writeQword = function(a, v)
    if a > MB and a < MB + 0x400 then op = v else mem[a] = v end
  end
  env.getTickCount = function() return 0 end
  env.sleep, env.processMessages, env.processMessagesPaintOnly = function() end, function() end, function() end
  env.synchronize = function(f, ...) return f(...) end
  env.getLuaEngine = function() return { Close = function() end } end
  env.createTimer = function()
    local t = { destroy = function() end }
    timers[#timers + 1] = t
    return t
  end

  local records = {}
  env.getAddressList = function() return { getMemoryRecordByID = function(id) return records[id] end } end
  local function run(src, rec)
    env.memrec = rec
    assert(load(src, 'emitted', 't', env))()
  end
  -- Ticks a record as CE does: a script that asked for the untick gets its [DISABLE] run once the timer fires.
  function s.tick(id)
    local rec = { ID = id, Active = false, Script = raw }
    records[id] = rec
    timers = {}
    run(enableSrc, rec)
    rec.Active = true
    for _, t in ipairs(timers) do if t.OnTimer then t.OnTimer(t) end end
    if not rec.Active then run(disableSrc, rec) end
    return rec.Active
  end
  function s.restart(pid) s.pid = pid; for _, rec in pairs(records) do rec.Active = false end end
  function s.untick(id) records[id].Active = false; run(disableSrc, records[id]) end
  -- What a chain on [UE_GameEngine] reads: the engine, or nil when the symbol is gone or its memory is.
  function s.reads()
    local a = syms[SYM]
    if not a then return nil end
    if a == s.slot then return 'slot' end
    return s.live[a] == s.pid and mem[a] or 'freed'
  end
  function s.buffers() local n = 0; for _ in pairs(s.live) do n = n + 1 end; return n end
  function s.marker() return syms[BUF] end
  return s
end

local s = session()
check('one record: ticked, and the symbol reads the engine', s.tick(1) and s.reads() == ENGINE, s.reads())
s.untick(1)
check('...unticked: the symbol and the buffer are gone', s.reads() == nil and s.buffers() == 0 and s.marker() == nil, s.buffers())

s = session()
s.tick(1); s.tick(2)
check('two records: the symbol reads the engine, in one buffer', s.reads() == ENGINE and s.buffers() == 1, s.buffers())
s.untick(1)
check('...the older one unticked: the newer still reads it', s.reads() == ENGINE, s.reads())
s.untick(2)
check('...the last one unticked: nothing is left', s.reads() == nil and s.buffers() == 0, s.buffers())

s = session()
s.tick(1); s.tick(2); s.untick(2)
check('the newer one unticked first: the older still reads it', s.reads() == ENGINE, s.reads())
s.untick(1)
check('...and frees it', s.reads() == nil and s.buffers() == 0, s.buffers())

s = session()
s.tick(1)
s.engine = nil
check('a second record whose enable fails does not stay ticked', not s.tick(2))
check('...it says why', #s.said == 1, #s.said)
check('...and the first one still reads the engine', s.reads() == ENGINE, s.reads())
s.untick(1)
check('......and frees its buffer', s.reads() == nil and s.buffers() == 0, s.buffers())

s = session()
s.tick(1)
s.slot = SLOT
s.tick(2)
check('a second record that finds the slot moves the symbol there, and the buffer goes', s.reads() == 'slot' and s.buffers() == 0, s.reads())
s.untick(2)
check('...the first one keeps the symbol', s.reads() == 'slot', s.reads())
s.untick(1)
check('...and releases it', s.reads() == nil, s.reads())

-- The game was restarted: a buffer of the old process is not this one's to free. CE unticked the row and ran nothing.
s = session()
s.tick(1)
s.restart(200)
s.tick(1); s.untick(1)
check('after a game restart, ticked again and unticked: nothing is left', s.reads() == nil and s.marker() == nil and s.buffers() == 1, s.reads())

s = session()
s.tick(1)
s.pid = 200
s.tick(2)
check('after a game restart the symbol reads the new game', s.reads() == ENGINE, s.reads())
s.untick(1); s.untick(2)
check('...and nothing is freed at the old game\'s address', s.wrongFrees == 0, s.wrongFrees)

print(string.format('%d checks, %d failure(s)', checks, fails))
os.exit(fails == 0 and 0 or 1)
