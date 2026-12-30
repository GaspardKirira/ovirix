#!/usr/bin/env python3
"""Real in-engine terrain views; stationary panoramas do not count as exploration."""
import argparse
import hashlib
import json
import re
import shlex
import subprocess
import time
from datetime import datetime
from device_support import Device, ROOT, PACKAGE

SCENES={
 'plain':('999',None,'1.50:0.07,-1.5:-0.04'),
 'cliff':('424242',None,'0.51:0.50,1.2:0.25'),
 'summit':('999','1504.5,544.01,-95.5','-1.6:-0.1,0.70:0.03'),
 'snow':('999','2240.5,754.01,-639.5','0.66:0.02,-1.8:-0.15'),
 'ice':('999','3840.5,567.01,-1599.5','-0.7:-0.2,1.1:-0.12'),
 'beach':('999','-63.5,68.01,-191.5','1.5:0.08,0.2:-0.1'),
 'canyon':('999','704.5,123.01,-415.5','0.8:0.2,-0.8:0.2'),
 'cave':('999','2240.5,356.01,-639.5','0:0.12,1.57:0.05,-1.57:0.08,0:0.7'),
 'highland':('20261229',None,'-0.43:0.5,1.0:0.15'),
}
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--adb',default='adb');p.add_argument('--serial',required=True)
p.add_argument('--label',required=True);p.add_argument('--scene',action='append',choices=tuple(SCENES))
p.add_argument('--warmup',type=int,default=55)
p.add_argument('--cool-between-scenes',action='store_true',help='Require measured thermal headroom before every independent scene')
a=p.parse_args()
if not re.fullmatch('[A-Za-z0-9-]+',a.label):p.error('Invalid evidence label')
e=ROOT/'docs/reports/evidence/phase-06'
if list(e.glob(a.label+'-*-live.log')):p.error('Evidence label already used')
selected_scenes=a.scene or list(SCENES)
def cooldown(name):
    subprocess.run(['python3',str(ROOT/'scripts/wait_device_cooldown.py'),
                    '--adb',a.adb,'--serial',a.serial,
                    '--label',a.label+'-'+name+'-preflight'],check=True)
if a.cool_between_scenes:cooldown(selected_scenes[0])
d=Device(6,a.adb,a.serial,a.label+'-device.log');d.install('--es','ovirix.seed','999')
d.check('Success' in d.run('install','-r',str(ROOT/'input-tests/build/outputs/apk/debug/input-tests-debug.apk')),'Panorama test APK installed')
summary={'scenario':'stationary in-engine visual qualification; not prolonged exploration','cool_between_scenes':a.cool_between_scenes,'apk_sha256':hashlib.sha256((ROOT/'app/build/outputs/apk/debug/app-debug.apk').read_bytes()).hexdigest(),'scenes':[]}
for scene_index,name in enumerate(selected_scenes):
    seed,position,views=SCENES[name];label=a.label+'-'+name
    if a.cool_between_scenes and scene_index:cooldown(name)
    since=d.run('shell','date','+%m-%d %H:%M:%S.000').strip()
    command=['am','instrument','-w','--no-hidden-api-checks','-e','mode','panorama','-e','seed',seed,'-e','warmup',str(a.warmup*1000),'-e','views',views,'-e','view_wait','10000','-e','postwait','3000']
    if position:command+=['-e','position',position]
    command+=['com.gaspardkirira.ovirix.inputtests/org.ovirix.test.NativeInputInstrumentation']
    with d.transcript.open('a') as file:file.write('$ '+shlex.join(d.base+['shell',shlex.join(command)])+'\n')
    live=e/(label+'-live.log');result=e/(label+'-instrumentation.log');captured=set();started=time.monotonic();next_thermal=started;thermal_samples=0
    with live.open('w') as file,result.open('w') as output:
        collector=subprocess.Popen(d.base+['logcat','-v','threadtime','-T',since,'Ovirix:V','OvirixTest:V','*:S'],stdout=file,stderr=subprocess.STDOUT)
        process=subprocess.Popen(d.base+['shell',shlex.join(command)],stdout=output,stderr=subprocess.STDOUT)
        try:
            while process.poll() is None:
                time.sleep(.5);logs=live.read_text()
                if time.monotonic()>=next_thermal:
                    thermal=d.run('shell','dumpsys','thermalservice',record=False)
                    (e/(label+f'-thermal-{thermal_samples:03d}.log')).write_text(thermal)
                    status=re.search(r'Thermal Status:\s*(\d+)',thermal)
                    if status and int(status[1])>=3:raise RuntimeError('Severe thermal state: stop only Ovirix capture for cooling')
                    print('Scene',name,'thermal_status',int(status[1]) if status else None,flush=True)
                    thermal_samples+=1;next_thermal=time.monotonic()+30
                if time.monotonic()-started>a.warmup+160:raise RuntimeError('Panorama deadline exceeded: '+name)
                for index in re.findall(r'QUALIFICATION panorama view; index=(\d+)',logs):
                    if index not in captured:
                        d.require_foreground();d.capture(label+'-'+index+'.png');captured.add(index)
                        print('Captured',label,index,flush=True)
                if 'Qualification failed' in logs:break
            process.wait(timeout=15)
        finally:
            if process.poll() is None:
                d.run('shell','am','force-stop',PACKAGE);process.terminate();process.wait(timeout=10)
            collector.terminate();collector.wait(timeout=5)
    logs=live.read_text()
    d.check('PASS: native queue panorama completed' in result.read_text(),'Panorama completed: '+name)
    d.check(len(captured)==len(views.split(',')),'All requested viewpoints captured: '+name)
    d.check(not re.search(r'\bE Ovirix(?:Test)?\b|EGL error:|OpenGL error:|; FAIL|Unsafe qualification start rejected',logs),'No application/graphics/pose error: '+name)
    memory_pids=set(re.findall(r'\s(\d+)\s+\d+ I Ovirix\s+: World:',logs))
    for pid in memory_pids:
        crash=d.run('logcat','-b','crash','-d','-v','threadtime','-T',since,'--pid='+pid,record=False)
        (e/(label+'-crash-'+pid+'.log')).write_text(crash or '(no entries)\n')
        d.check(not re.search(r'Fatal signal|FATAL EXCEPTION|backtrace:',crash),'No fatal crash: '+name)
    def timestamp(line):return datetime.strptime('2026-'+line[:18],'%Y-%m-%d %H:%M:%S.%f').timestamp()
    settled=[]
    for line in logs.splitlines():
        marker=re.search(r'QUALIFICATION panorama view; index=(\d+)',line)
        if not marker:continue
        begin=timestamp(line)
        samples=[]
        for perf in logs.splitlines():
            if 'Perf:' in perf and begin+1<=timestamp(perf)<=begin+8:
                samples.append({k:float(v) for k,v in re.findall(r'(fps|gpu_ms|render_ms)=(-?[\d.]+)',perf)})
        if not samples:raise RuntimeError('No settled performance samples for '+name+' view '+marker[1])
        settled.append({'view':int(marker[1]),'fps_min':min(s['fps'] for s in samples),
                        'fps_mean':sum(s['fps'] for s in samples)/len(samples),
                        'gpu_ms_max':max(s['gpu_ms'] for s in samples),'sample_windows':len(samples)})
    d.check(len(settled)==len(captured),'All captured views have settled performance windows: '+name)
    summary['scenes'].append({'name':name,'seed':seed,'requested_position':position,'requested_views':views,'actual_views':re.findall(r'QUALIFICATION panorama view; (.*)',logs),'pictures':[label+'-'+i+'.png' for i in sorted(captured)],'settled_view_performance':settled})
    (e/(a.label+'.json')).write_text(json.dumps(summary,indent=2)+'\n')
exits=d.run('shell','dumpsys','activity','exit-info',PACKAGE)
d.check(not re.search(r'reason=\d+ \((?:CRASH|CRASH_NATIVE|ANR)\)',exits),'No crash/ANR in own application history')
print('Technical scene capture complete; inspect the actual images before checking visual criteria.',flush=True)
summary['all_settled_views_at_least_30_fps']=all(v['fps_min']>=30 for scene in summary['scenes'] for v in scene['settled_view_performance'])
(e/(a.label+'.json')).write_text(json.dumps(summary,indent=2)+'\n')
if not summary['all_settled_views_at_least_30_fps']:raise SystemExit('FAIL: at least one settled view is below30FPS; evidence retained')
