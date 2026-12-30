#!/usr/bin/env python3
"""Derive phase-6 measurements from continuous device logs, excluding explicit idle pauses."""
import argparse
from datetime import datetime
import json
import math
from pathlib import Path
import re
import statistics
import subprocess
from device_support import ROOT
p=argparse.ArgumentParser(description=__doc__);p.add_argument('label');p.add_argument('--partial',action='store_true');p.add_argument('--checkpoint');p.add_argument('--require-30-fps',action='store_true');a=p.parse_args()
if a.checkpoint and not re.fullmatch('[A-Za-z0-9-]+',a.checkpoint):p.error('Invalid checkpoint name')
stem=a.label+('-checkpoint-'+a.checkpoint if a.checkpoint else '')
e=ROOT/'docs/reports/evidence/phase-06';lines=(e/(a.label+'-live.log')).read_text().splitlines()
def stamp(line):return datetime.strptime('2026-'+line[:18],'%Y-%m-%d %H:%M:%S.%f').timestamp()
begin=next((line for line in lines if 'QUALIFICATION exploration begin;' in line),None)
if begin is None:raise SystemExit('No exploration start recorded')
start=stamp(begin);end=next((stamp(line) for line in lines if 'QUALIFICATION exploration end;' in line),None)
if a.checkpoint:
    end=next((stamp(line) for line in lines if 'QUALIFICATION waypoint checkpoint; name='+a.checkpoint+';' in line),None)
if end is None and not a.partial:raise SystemExit('Incomplete exploration: use --partial for diagnostics only')
end=end or stamp(lines[-1]);paused=False;pause_start=None;pauses=[];active=[]
for line in lines:
    if len(line)<18 or not line[:2].isdigit():continue
    when=stamp(line)
    if when<start or when>end:continue
    if 'QUALIFICATION checkpoint pause begin;' in line:paused=True;pause_start=when
    if 'QUALIFICATION checkpoint pause end;' in line:
        pauses.append((pause_start,when));paused=False
    if not paused:active.append((when,line))
if paused:pauses.append((pause_start,end))
perf=[(when,{k:float(v) for k,v in re.findall(r'(\w+)=([\d.]+)',line)}) for when,line in active if 'Perf:' in line]
players=[]
for when,line in active:
    m=re.search(r'Player: pos=([-.\d]+),([-.\d]+),([-.\d]+).*ground=([01])',line)
    if m:players.append((when,*map(float,m.groups()[:3]),int(m[4])))
fps=[v['fps'] for _,v in perf]
if not fps or len(players)<2:raise SystemExit('Insufficient samples')
for _,v in perf:
    assert v['resident']<=v['limit'] and v['gpu']<=v['limit'], 'Observed chunk cache exceeds its bound'
    assert v['cpu_pending']<=v['limit'] and v['lod_nodes']<=4096 and v['lod_pending']<=4096, 'Observed generation queue exceeds its bound'
    assert v['uploads_total']<=3*v['presented_total'], 'Observed uploads exceed two near plus one LOD per successful frame'
def percent(values,p):return sorted(values)[min(len(values)-1,int((len(values)-1)*p))]
# Do not infer an unprovided random seed from the host argument.
seeds=re.findall(r'World: generator=\d+ seed=(\d+)', '\n'.join(lines));seed=seeds[-1] if seeds else None
versions=re.findall(r'World: generator=(\d+) seed=', '\n'.join(lines));generator=int(versions[-1]) if versions else None
duration=end-start-sum(b-a for a,b in pauses)
path=sum(math.hypot(q[1]-p[1],q[3]-p[3]) for p,q in zip(players,players[1:]) if q[0]-p[0]<1)
result={'complete':not a.partial and not a.checkpoint,'segment_complete':bool(a.checkpoint) and not a.partial,'scope':a.checkpoint or 'entire exploration','seed':seed,'active_input_seconds':duration,'idle_pause_seconds':sum(b-a for a,b in pauses),'fps_windows':len(fps),'fps_mean':statistics.mean(fps),'fps_min':min(fps),'fps_p05':percent(fps,.05),'fps_p50':statistics.median(fps),'fps_p95':percent(fps,.95),'windows_below_30':sum(v<30 for v in fps),'player_samples':len(players),'sampled_horizontal_metres':path,'start_position':players[0][1:4],'end_position':players[-1][1:4],'min_y':min(v[2] for v in players),'max_y':max(v[2] for v in players),'chunk_centres':len(set(re.findall(r' center=(-?\d+,-?\d+)', '\n'.join(line for _,line in active))))}
result['observed_budget_checks_passed']=True
result['all_windows_at_least_30']=min(fps)>=30
for key in ('resident','limit','gpu','lod_nodes','lod_pending','gpu_bytes','cpu_pending','generated','unloaded','drawn','lod_drawn','lod_occluded','gen_ms','mesh_ms','upload_ms','lod_ms','render_ms','gpu_ms','swap_ms','tick_max_ms','tick_p95_ms','draw_calls','volume_active','volume_gen_ms','volume_upload_ms'):
    values=[v[key] for _,v in perf if key in v];result[key+'_max_sampled']=max(values) if values else None
positions=e/(stem+'-positions.csv');positions.write_text(''.join(f'{x},{y},{z},{ground}\n' for _,x,y,z,ground in players))
if seed:
    binary=str(ROOT/'build/host/check_terrain_trace');current=int(subprocess.check_output([binary,'--version'],text=True))
    checks=[]
    for version in dict.fromkeys((generator,current)):
        check=subprocess.run([binary,seed,str(positions),str(version)],text=True,capture_output=True)
        checks.append(check.stdout+check.stderr);check.check_returncode()
    (e/(stem+'-collision-check.log')).write_text(''.join(checks))
    result['generator']=generator;result['collision_checks_against_generators']=list(dict.fromkeys((generator,current)))
if not a.partial:(e/(stem+'-analysis.json')).write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps(result,indent=2))
if a.require_30_fps and min(fps)<30:raise SystemExit('30 FPS target failed; raw data and analysis retained')
