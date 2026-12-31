"""[STARK-DRAIN-OFF-GAME-THREAD] Show the drain gate leave a queued request to the game thread: freeze ONLY the game thread, queue one
invoke, call ProcessEvent from a thread of Cheat Engine's, resume. The DLL logs "left 1 queued request(s)" and the invoke still answers.

    uv run python tools/verify/stark_worker_skip.py <game-thread-tid> [process name, default DumperTest58]

Needs the game started by launch_dumpertest.py (its pid is in out/host.pid) with the DLL injected, and one Cheat Engine with the
AOBMaker plugin. The thread id is the first line of `uv run python tools/verify/suspend.py threads <process>`.
"""
import glob
import os
import pathlib
import re
import subprocess
import sys
import threading
import time

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "verify"))
from pipe_client import PipeClient  # noqa: E402

if len(sys.argv) < 2:
    sys.exit(__doc__)
os.chdir(ROOT)
proc = sys.argv[2] if len(sys.argv) > 2 else "DumperTest58"
pid=int(open('out/host.pid').read()); gt=sys.argv[1]
def run(*a): r=subprocess.run(['uv','run','python',*a],capture_output=True,text=True,encoding='utf-8',errors='replace'); return (r.stdout+r.stderr).strip()
c=PipeClient(pid=pid,timeout=60); c.connect()
k=c.request('find_instances',class_name='KismetSystemLibrary',limit=2)['instances'][0]
f={x['name']:x for x in c.request('walk_functions',addr=k['class_addr'])['functions']}
fn=f['IsPackagedForDistribution']; print(fn['addr'],fn['parms_size'],k['addr'])
log=os.path.expandvars(r'%LOCALAPPDATA%\UE5CEDumper\Logs')+'\\'+proc
txt=''.join(open(x,encoding='utf-8',errors='replace').read() for x in glob.glob(log+r'\*-0.log'))
pe=re.findall(r'hook installed at (0x[0-9A-F]+)',txt)[-1]; print('PE',pe)
open('out/ws.lua','w').write(f'''openProcess({pid})
local b=allocateMemory(4096); writeBytes(b,0,0,0,0,0,0,0,0)
local r={{}}
for i=1,3 do local s,e=executeCodeEx(1,3000,{pe},{k['addr']},{fn['addr']},b); r[#r+1]=tostring(s)..'/'..tostring(e) end
return table.concat(r,' ')..' ret='..tostring(readBytes(b,1))''')
print('CE, game thread running, nothing queued:',run('tools/verify/ce_lua_eval.py','--file','out/ws.lua'))
res={}
def fire():
    t=time.time(); r=c.request('invoke_function',class_name='KismetSystemLibrary',func_name='IsPackagedForDistribution'); res['r']=(r.get('result'),r.get('result_hex'),r.get('error'),round(time.time()-t,2))
print(run('tools/verify/suspend.py','suspend-tid',proc,gt).splitlines()[-1])
try:
    t=threading.Thread(target=fire); t.start(); time.sleep(.3)
    print('CE, game thread frozen, one queued:',run('tools/verify/ce_lua_eval.py','--file','out/ws.lua'),'answered yet:',res)
finally: print(run('tools/verify/suspend.py','resume-tid',proc,gt).splitlines()[-1])
t.join(15); print('the queued invoke:',res); c.close()
for l in open(max(glob.glob(log+r'\pipe-0.log')),encoding='utf-8',errors='replace'):
    if 'queued' in l and 'left' in l: print(l.strip())
