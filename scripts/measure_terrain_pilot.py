#!/usr/bin/env python3
"""Stationary on-device phase-6 diagnostic; never counted as prolonged exploration."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import statistics
import subprocess
import time
from device_support import Device, ROOT, PACKAGE
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--adb',default='adb');p.add_argument('--serial',required=True)
p.add_argument('--label',required=True);p.add_argument('--seconds',type=int,default=90)
p.add_argument('--seed',default='999');p.add_argument('--look',default='0.85,0.1');p.add_argument('--position')
a=p.parse_args()
if not re.fullmatch(r'[a-zA-Z0-9-]+',a.label):p.error('invalid evidence label')
d=Device(6,a.adb,a.serial,a.label+'.log')
flags=['--es','ovirix.seed',a.seed,'--es','ovirix.look',a.look,'--es','ovirix.diagnostics','1']
if a.position:flags+=['--es','ovirix.position',a.position]
d.install(*flags)
file=(d.evidence/(a.label+'-live.log')).open('w')
collector=subprocess.Popen(d.base+['logcat','-b','main','-v','threadtime','-T',d.start_time,'--pid='+d.pid,'Ovirix:V','*:S'],stdout=file,stderr=subprocess.STDOUT)
samples=[];start=time.monotonic()
try:
    while time.monotonic()-start<a.seconds:
        time.sleep(min(15,max(.1,a.seconds-(time.monotonic()-start))))
        if not d.foreground():raise RuntimeError('Ovirix lost foreground')
        mem=d.run('shell','dumpsys','meminfo',PACKAGE,record=False)
        thermal=d.run('shell','dumpsys','thermalservice',record=False)
        (d.evidence/f'{a.label}-memory-{len(samples):02d}.log').write_text(mem)
        (d.evidence/f'{a.label}-thermal-{len(samples):02d}.log').write_text(thermal)
        match=re.search(r'TOTAL PSS:\s*(\d+)',mem)
        samples.append({'elapsed':round(time.monotonic()-start,2),'pss_kib':int(match[1]) if match else None})
        lines=(d.evidence/(a.label+'-live.log')).read_text().splitlines()
        print(a.label,samples[-1],next((s for s in reversed(lines) if 'Perf:' in s),'no Perf'),flush=True)
    d.capture(a.label+'.png');d.finish()
finally:
    collector.terminate();collector.wait(timeout=5);file.close()
logs=(d.evidence/(a.label+'-live.log')).read_text();fps=[float(x) for x in re.findall(r'Perf: fps=([\d.]+)',logs)]
result={'scenario':'stationary diagnostic, not prolonged exploration','seed':a.seed,'position':a.position,'look_requested':a.look,'duration':a.seconds,'pid':d.pid,'apk_sha256':hashlib.sha256((ROOT/'app/build/outputs/apk/debug/app-debug.apk').read_bytes()).hexdigest(),'memory':samples,'fps_windows':len(fps),'fps_mean':statistics.mean(fps),'fps_min':min(fps),'fps_min_last_30_windows':min(fps[-30:])}
result['actual_player_records']=re.findall(r'Player: pos=([-0-9.,]+) yaw=([-0-9.]+) pitch=([-0-9.]+)',logs)
(d.evidence/(a.label+'.json')).write_text(json.dumps(result,indent=2)+'\n')
