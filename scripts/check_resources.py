#!/usr/bin/env python3
"""Preflight for one Ovirix heavy task; never controls other projects."""
import argparse,json,os,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--output',type=Path);a=p.parse_args()
mem={k:int(v.split()[0]) for k,v in (line.split(':',1) for line in Path('/proc/meminfo').read_text().splitlines())};available=mem['MemAvailable']/1048576
pressure={k:Path('/proc/pressure/'+k).read_text().strip() for k in ('memory','cpu','io')}
vm=subprocess.check_output(['vmstat','1','3'],text=True);rows=[l.split() for l in vm.splitlines()[2:]];paging=any(int(r[6])+int(r[7])>1024 for r in rows[-2:])
full=float(pressure['memory'].split('full ',1)[1].split()[0].split('=')[1]);load=os.getloadavg();disk=os.statvfs('.')
io_full=float(pressure['io'].split('full ',1)[1].split()[0].split('=')[1])
allowed=available>=4 and not paging and full<1 and load[0]<8 and io_full<10
processes=subprocess.check_output(['ps','-eo','pid,ppid,comm,%cpu,%mem,rss','--sort=-rss'],text=True)
compilers=[]
for line in processes.splitlines()[1:]:
    row=line.split()
    if len(row)<6 or row[2] not in ('ninja','cmake','cc1plus','clang++','g++','c++','ld.lld','mold','java','rustc'):continue
    try:cwd=os.readlink('/proc/'+row[0]+'/cwd')
    except OSError:cwd=None
    compilers.append({'pid':int(row[0]),'command':row[2],'cwd':cwd,
                      'project_hint':'Ovirix' if cwd and '/gk/ovirix' in cwd else 'Vix' if cwd and 'vix' in cwd.lower() else 'unknown'})
result={'timestamp':time.strftime('%Y-%m-%dT%H:%M:%S%z'),'mem_available_gib':available,'swap_used_kib':mem['SwapTotal']-mem['SwapFree'],'load':load,'pressure':pressure,'paging_heavy':paging,'disk_available_gib':disk.f_bavail*disk.f_frsize/1073741824,'workers':1 if available<6 or load[0]>4 else 2,'heavy_task_allowed':allowed,'vmstat':vm,'compiler_processes_visible_in_execution_namespace':compilers,'processes_visible_in_execution_namespace':processes}
text=json.dumps(result,indent=2);print(text)
if a.output:a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(text+'\n')
raise SystemExit(0 if allowed else 2)
