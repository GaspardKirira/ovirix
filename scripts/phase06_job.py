#!/usr/bin/env python3
"""Durable, bounded execution of the existing phase-6 phone qualifiers.

Long host collections have received SIGTERM; its source was not identified.
This wrapper preserves their status independently, without changing phone
settings or restarting completed tests. It controls only groups it creates.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import signal
import subprocess
import sys
import time

ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--label',required=True);p.add_argument('--timeout',type=int,required=True)
p.add_argument('--detach',action='store_true');p.add_argument('command',nargs=argparse.REMAINDER)
a=p.parse_args();command=a.command[1:] if a.command[:1]==['--'] else a.command
allowed={'qualify_terrain_walk.py','capture_terrain_scenes.py','qualify_terrain_final.py',
         'measure_surface_frames.py','measure_device_power.py'}
if not re.fullmatch('[A-Za-z0-9-]+',a.label) or not 30<=a.timeout<=7200:p.error('Invalid label or deadline')
if len(command)<2 or Path(command[0]).name not in ('python3','python') or Path(command[1]).resolve().parent!=ROOT/'scripts' or Path(command[1]).name not in allowed:
    p.error('Only the existing Ovirix phase-6 phone qualifiers are supported')
folder=ROOT/'docs/reports/evidence/phase-06';state_path=folder/(a.label+'-job.json')
if state_path.exists():p.error('Job label already used; preserve its evidence')
if a.detach:
    console=folder/(a.label+'-job-console.log')
    if console.exists():p.error('Job console already exists')
    arguments=[x for x in sys.argv[1:] if x!='--detach']
    with console.open('w') as output:
        child=subprocess.Popen([sys.executable,str(Path(__file__).resolve()),*arguments],
                               cwd=ROOT,stdout=output,stderr=subprocess.STDOUT,start_new_session=True)
    print('Ovirix qualification job started:',child.pid,'status:',state_path,flush=True)
    raise SystemExit(0)

os.chdir(ROOT);apk=ROOT/'app/build/outputs/apk/debug/app-debug.apk'
digest=lambda:hashlib.sha256(apk.read_bytes()).hexdigest()
state={'status':'running','pid':os.getpid(),'cwd':str(ROOT),'command':command,
       'timeout_seconds':a.timeout,'started_epoch':time.time(),'apk_sha256':digest()}
def save():state_path.write_text(json.dumps(state,indent=2)+'\n')
def interrupted(number,frame):raise KeyboardInterrupt('Job interrupted by signal '+str(number))
signal.signal(signal.SIGTERM,interrupted);save();child=None;exit_code=1
try:
    child=subprocess.Popen(command,start_new_session=True)
    state['owned_child_process_group']=child.pid;save()
    exit_code=child.wait(timeout=a.timeout)
    if digest()!=state['apk_sha256']:raise RuntimeError('APK changed during qualification')
    state['status']='completed' if exit_code==0 else 'failed'
except BaseException as error:
    exit_code=1
    state['status']='interrupted';state['error']=type(error).__name__+': '+str(error)
    if child is not None and child.poll() is None:
        os.killpg(child.pid,signal.SIGINT)
        try:child.wait(timeout=15)
        except subprocess.TimeoutExpired:
            os.killpg(child.pid,signal.SIGTERM)
            try:child.wait(timeout=10)
            except subprocess.TimeoutExpired:
                os.killpg(child.pid,signal.SIGKILL);child.wait(timeout=5)
    # Passive collectors never interrupt a simultaneous Ovirix route.
    if Path(command[1]).name.startswith(('qualify_','capture_')):
        def value(option):return command[command.index(option)+1]
        try:
            subprocess.run([value('--adb'),'-s',value('--serial'),'shell','am','force-stop',
                            'com.gaspardkirira.ovirix'],timeout=15,check=False)
        except (ValueError,subprocess.SubprocessError):pass
finally:
    state.update(exit_code=exit_code,finished_epoch=time.time());save()
    print('Ovirix qualification job:',state['status'],'exit:',exit_code,flush=True)
raise SystemExit(exit_code if exit_code>=0 else 1)
