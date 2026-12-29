--[[
  teleport_busy_test.lua
  UE5CEDumper -- a teleport record that gave up waiting for the DLL mailbox sends nothing and says so, also when the
  mailbox frees itself just after it gave up.

  WHAT IT RUNS
    fixtures/teleport_recall.lua.txt and fixtures/teleport_clear_all.lua.txt: the records TeleportScriptGenerator emits,
    as they are. The C# test TeleportScriptGeneratorTests.TheTeleportFixtures_AreWhatTheGeneratorEmits fails when a file
    is no longer that text.

  RUNNING IT
      uv run python tools/verify/ce_lua53_host.py            (runs every suite on CE's own lua53-64.dll)
      out/ce_lua53/lua53ce.exe scripts/tests/teleport_busy_test.lua
    Exit 0 = all pass, 1 = a failure.
]]

local HERE = (arg and arg[0] or ''):gsub('[^/\\]*$', '')
local MB, CV = 0x10000, 0x20000            -- the mailbox and its contract block

local fails, checks = 0, 0
local function check(name, cond, got)
  checks = checks + 1
  if cond then print('  ok    ' .. name)
  else fails = fails + 1; print('  FAIL  ' .. name .. '   got: ' .. tostring(got)) end
end

local function enableOf(file)
  local fh = assert(io.open(HERE .. 'fixtures/' .. file, 'rb'))
  local raw = fh:read('a'):gsub('\r\n', '\n')
  fh:close()
  return assert(raw:match('%[ENABLE%]%s*{%$lua}%s*(.-)%s*{%$asm}'), file .. ' has no [ENABLE] block')
end

-- Runs a record. `cmdAt(ms, reads)` is what the command word holds at that time, on that read of it.
local function fire(file, cmdAt)
  local now, reads, sent, said, closed, timer = 0, 0, 0, {}, false, nil
  local env = setmetatable({}, { __index = _G })
  env.syntaxcheck = false
  env.memrec = { Active = true, ID = 1 }
  env.print = function() end
  env.showMessage = function(m) said[#said + 1] = m end
  env.getAddressSafe = function(n)
    return ({ g_invokeMailbox = MB, g_mailboxContract = CV })[n]
  end
  env.readInteger = function(a)
    if a == CV then return 1127564629 end      -- the contract block's magic
    if a == CV + 4 then return 999 end         -- newest contract served
    if a == CV + 8 then return 1 end           -- oldest
    if a == MB then
      reads = reads + 1
      if sent > 0 then return 0 end
      return cmdAt(now, reads)
    end
    if a == MB + 4 then return 1 end           -- status: done
    return 0
  end
  env.readBytes = function() return { 0 } end
  env.writeInteger = function(a, v) if a == MB and v ~= 0 then sent = sent + 1 end end
  env.writeQword, env.writeDouble, env.writeBytes = function() end, function() end, function() end
  env.getTickCount = function() return now end
  env.sleep = function() now = now + 16 end
  env.processMessages, env.processMessagesPaintOnly = function() end, function() end
  env.synchronize = function(f, ...) return f(...) end
  env.getLuaEngine = function() return { Close = function() closed = true end } end
  env.createTimer = function() timer = { destroy = function() end }; return timer end
  assert(load(enableOf(file), file, 't', env))()
  if timer and timer.OnTimer then timer.OnTimer(timer) end
  return { sent = sent, said = table.concat(said, ' | '), closed = closed, ticked = env.memrec.Active }
end

local RECALL, CLEAR = 'teleport_recall.lua.txt', 'teleport_clear_all.lua.txt'
local function idle() return 0 end
local function busy() return 7 end

-- Busy on every read of the wait, free on the first one after it gave up.
local function freesAfter(file)
  local last = 0
  fire(file, function(_, n) last = n; return 7 end)
  return function(give) return function(_, n) return n >= last + give and 0 or 7 end end
end

local r = fire(RECALL, idle)
check('a free mailbox: the recall is sent, and nothing is said', r.sent == 1 and r.said == '', r.said)
check('...the window closes and the record unticks', r.closed and not r.ticked)

r = fire(RECALL, busy)
check('a busy mailbox: nothing is sent', r.sent == 0, r.sent)
check('...it says so once', r.said:find('mailbox busy', 1, true) and not r.said:find(' | ', 1, true), r.said)
check('...the window stays and the record unticks', not r.closed and not r.ticked)

-- The last read of a busy run is the one after the wait, where there is one.
for give = 0, 1 do
  r = fire(RECALL, freesAfter(RECALL)(give))
  check('freed just after the wait gave up (' .. give .. '): it says so, or the recall went through whole',
        (r.sent == 0 and r.said:find('mailbox busy', 1, true)) or (r.sent == 1 and r.said == '' and r.closed),
        string.format('sent %d, said "%s"', r.sent, r.said))
end

r = fire(CLEAR, idle)
check('Clear all on a free mailbox says nothing', r.sent > 0 and r.said == '', r.said)

-- Free for the wait, taken by another command before the slot is sent.
r = fire(CLEAR, function(_, n) return n == 2 and 7 or 0 end)
check('Clear all: a slot another command got in front of is not passed over in silence', r.said ~= '' and not r.closed, r.said)

print(string.format('%d checks, %d failure(s)', checks, fails))
os.exit(fails == 0 and 0 or 1)
