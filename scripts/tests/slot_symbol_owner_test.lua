--[[
  slot_symbol_owner_test.lua
  UE5CEDumper -- [A1-SLOTSYM-FAILED] a record releases a shared symbol only if it registered it.

  WHY
    CE runs a record's [DISABLE] on the deferred untick after a FAILED enable too, and a failed enable returns before it
    registers anything. If its [DISABLE] still counted down, a second "Get GWorld" record that failed would take the
    symbol from the first one, which is ticked and working.

  WHAT IT RUNS
    fixtures/slot_symbol.lua.txt: the register and release blocks CeLuaHygiene emits, as they are. The C# test
    CeLuaHygieneTests.TheSlotSymbolFixture_IsWhatTheEmittersEmit fails when the file is no longer that text.

  RUNNING IT
      uv run python tools/verify/ce_lua53_host.py            (runs every suite on CE's own lua53-64.dll)
      out/ce_lua53/lua53ce.exe scripts/tests/slot_symbol_owner_test.lua
    Exit 0 = all pass, 1 = a failure.
]]

local HERE = (arg and arg[0] or ''):gsub('[^/\\]*$', '')
local fh = assert(io.open(HERE .. 'fixtures/slot_symbol.lua.txt', 'rb'))
local raw = fh:read('a'):gsub('\r\n', '\n')
fh:close()
local register, release = raw:match('^(.-)%-%- %[DISABLE%]\n(.*)$')
assert(register and release, 'the fixture has no [DISABLE] line')

local fails, checks = 0, 0
local function check(name, cond, got)
  checks = checks + 1
  if cond then print('  ok    ' .. name)
  else fails = fails + 1; print('  FAIL  ' .. name .. '   got: ' .. tostring(got)) end
end

-- One Cheat Engine session: the symbols and the Lua globals live on between the scripts.
local function session()
  local syms, said = {}, {}
  local env = setmetatable({}, { __index = _G })
  env.addr = 0x1000
  env.dbg = function(m) said[#said + 1] = m end
  env.getAddressSafe = function(n) return syms[n] end
  env.registerSymbol = function(n, a) syms[n] = a end
  env.unregisterSymbol = function(n) syms[n] = nil end
  local s, rows = {}, {}
  env.getAddressList = function() return { getMemoryRecordByID = function(id) return rows[id] end } end
  local function run(src, id)
    if id then rows[id] = rows[id] or { ID = id, Active = false, Script = raw } end
    env.memrec = id and rows[id] or nil
    assert(load(src, 'emitted', 't', env))()
  end
  function s.enable(id) run(register, id); if id then rows[id].Active = true end end
  function s.disable(id) said = {}; run(release, id); if id then rows[id].Active = false end; return table.concat(said, '\n') end
  function s.attach() for _, r in pairs(rows) do r.Active = false end end   -- CE unticks every row and runs no [DISABLE]
  function s.open() rows = {} end                                           -- File > Open
  function s.stranger(id) rows[id] = { ID = id, Active = true, Script = 'another script' } end
  function s.has() return syms['UE_GWorld'] ~= nil end
  return s
end

local s = session()
s.enable(1)
local why = s.disable(2)
check('a record whose enable failed releases nothing', s.has(), 'the symbol is gone')
check('...and says so', why:find('never registered by this record', 1, true), why)
s.disable(1)
check('the record that registered it does', not s.has(), 'the symbol is still there')

s = session()
s.enable(1); s.enable(2)
s.disable(1)
check('with two holders the first to go leaves it', s.has(), 'the symbol is gone')
s.disable(1)
check('...also when its disable runs twice', s.has(), 'the symbol is gone')
s.disable(2)
check('...and the last one takes it', not s.has(), 'the symbol is still there')

s = session()
s.disable(1)
check('nothing registered, nothing to release', not s.has())
s.enable(1)
check('...and a later enable starts at one', s.has())
s.disable(1)
check('......and ends at none', not s.has(), 'the symbol is still there')

s = session()
s.enable(1); s.enable(2); s.attach()
s.enable(1)
s.disable(1)
check('rows Cheat Engine unticked on its own hold nothing', not s.has(), 'the symbol is still there')

s = session()
s.enable(1); s.open()
s.enable(5); s.enable(6)
s.disable(5)
check('rows of an earlier table hold nothing: the other row of this one does', s.has(), 'the symbol is gone')
s.disable(6)
check('...and the last one takes it', not s.has(), 'the symbol is still there')

s = session()
s.enable(1); s.open(); s.stranger(1)
s.enable(5)
s.disable(5)
check('a ticked row that took the ID of a holder holds nothing', not s.has(), 'the symbol is still there')

s = session()
s.enable(nil)
s.disable(nil)
check('a chunk run by hand has no record: the count alone decides', not s.has(), 'the symbol is still there')

print(string.format('%d checks, %d failure(s)', checks, fails))
os.exit(fails == 0 and 0 or 1)
