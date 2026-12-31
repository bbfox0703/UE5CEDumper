--[[
  ct_ownership_test.lua
  UE5CEDumper -- UE5CEDumper.CT's init record shuts down only a pipe server it started, in the process it started it in.

  HOW
    ue5_inject and ue5_shutdown are lifted verbatim from scripts/UE5CEDumper.CT (XML entities unescaped) and run
    against stubs: a fake process id, a fake mailbox initState, and a log of every DLL call. Nothing outside the repo.

  RUNNING IT
      uv run python tools/verify/ce_lua53_host.py            (runs every suite on CE's own lua53-64.dll)
      out/ce_lua53/lua53ce.exe scripts/tests/ct_ownership_test.lua
    Exit 0 = all pass, 1 = a failure.
]]

local HERE = (arg and arg[0] or ''):gsub('[^/\\]*$', '')
local f = assert(io.open(HERE .. '../UE5CEDumper.CT', 'rb'))
local ct = f:read('a'):gsub('\r\n', '\n'); f:close()
local function lift(name)
  local src = assert(ct:match('\n(function ' .. name .. '%(.-\nend)\n'), name .. ' not found in the .CT')
  src = src:gsub('&lt;', '<'):gsub('&gt;', '>'):gsub('&quot;', '"'):gsub('&amp;', '&')
  assert(load(src, name))()
end

local fails, checks = 0, 0
local function eq(got, want, name)
  checks = checks + 1
  if got == want then print('  ok    ' .. name)
  else fails = fails + 1; print(string.format('  FAIL  %s   got %s, want %s', name, tostring(got), tostring(want))) end
end

local IDLE, RUNNING, READY = 0, 1, 2
local PID, LOADED, STATE, CALLS, MESSAGES, TICK

DLL_PATH, DLL_PATH_ANSI = 'C:\\T\\UE5Dumper.dll', 'C:\\T\\UE5Dumper.dll'
function ue5_log() end
function ue5_logError() end
function ue5_dllSizeText() return '' end
function ue5_isAlreadyLoaded() return LOADED, 'version.dll', 'C:\\G\\version.dll' end
function ue5_findMailbox() return 0x1000 end
function readInteger() return STATE end
function getOpenedProcessID() return PID end
function getAddress() return LOADED and 0x2000 or 0 end
function showMessage(m) MESSAGES[#MESSAGES + 1] = m end
function getTickCount() TICK = TICK + 100; return TICK end
function sleep() if STATE == RUNNING then STATE = READY end end   -- a scan in flight finishes while we wait
function processMessagesPaintOnly() end
function injectDLL() LOADED, STATE = true, RUNNING; return true end
function ue5_callDLL(name)
  CALLS[#CALLS + 1] = name
  if name == 'UE5_AutoStart' and STATE == IDLE then STATE = RUNNING end
  return true
end
lift('ue5_inject'); lift('ue5_shutdown')

local function world(loaded, state)
  PID, LOADED, STATE, CALLS, MESSAGES, TICK = 100, loaded, state, {}, {}, 0
end
local function called(name)
  for _, c in ipairs(CALLS) do if c == name then return true end end
  return false
end

print('-- a proxy whose scan is still running is somebody else\'s start --')
world(true, RUNNING)
eq(ue5_inject(), false, 'the record does not stay ticked')
eq(called('UE5_AutoStart'), false, 'and does not join the start in flight')
eq(#MESSAGES, 1, 'it says so')
eq((MESSAGES[1] or ''):find('scan', 1, true) ~= nil, true, 'naming the scan')
ue5_shutdown()
eq(called('UE5_Shutdown'), false, 'unticking leaves the proxy\'s pipe up')

print('-- controls: a start of its own is claimed, and shut down on untick --')
world(false, IDLE)
eq(ue5_inject(), true, 'a fresh inject succeeds')
ue5_shutdown()
eq(called('UE5_Shutdown'), true, 'and its untick shuts the DLL down')
world(true, IDLE)
eq(ue5_inject(), true, 'a parked DLL is revived')
ue5_shutdown()
eq(called('UE5_Shutdown'), true, 'and its untick shuts it down')

print('-- the record started game A\'s server; CE is on game B now --')
world(false, IDLE)
eq(ue5_inject(), true, 'ticked in game A')
PID, STATE = 200, READY
ue5_shutdown()
eq(called('UE5_Shutdown'), false, 'unticking in game B leaves B\'s server alone')
PID = 100
ue5_shutdown()
eq(called('UE5_Shutdown'), false, 'and the claim ended with that untick')

print('-- a second click while the record waits, on a Cheat Engine whose wait takes clicks --')
do
  local paint, slept = processMessagesPaintOnly, sleep
  processMessagesPaintOnly = nil
  world(false, IDLE)
  local inner
  function sleep() end
  function processMessages() if inner == nil then inner = 'running'; inner = ue5_inject(); STATE = READY end end
  eq(ue5_inject(), true, 'the start goes on')
  eq(inner, true, 'and the click does not untick it')
  eq(#MESSAGES, 0, 'without a dialog')
  eq(UE5_StartedByThisRecord, true, 'the record owns what it started')
  processMessagesPaintOnly, sleep, processMessages = paint, slept, nil
end

print('-- the game exits while its scan runs --')
local steady = sleep
for _, before in ipairs({ RUNNING, IDLE }) do
  world(false, IDLE)
  function injectDLL() LOADED, STATE = true, before; return true end
  function sleep() if TICK > 1000 then STATE = nil end end
  eq(ue5_inject(), false, 'the record does not stay ticked')
  eq(TICK < 5000, true, 'the wait ends well before its limit')
  eq(#MESSAGES, 1, 'it says so')
  eq((MESSAGES[1] or ''):find('exited', 1, true) ~= nil and not MESSAGES[1]:find('AOB', 1, true), true, 'and says what happened')
end
sleep = steady

print(string.format('\n%d checks, %d failure(s)', checks, fails))
os.exit(fails == 0 and 0 or 1)
