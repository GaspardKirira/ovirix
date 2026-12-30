#!/usr/bin/env python3
"""Measured Ovirix-only MotionEvent exploration; keeps raw evidence, never teleports a route."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import statistics
import subprocess
import time
from device_support import Device, ROOT, PACKAGE

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--adb',default='adb');p.add_argument('--serial',required=True)
p.add_argument('--label',required=True);p.add_argument('--seed',default='999')
p.add_argument('--route',type=Path);p.add_argument('--position');p.add_argument('--look')
p.add_argument('--seconds',type=int,default=1800);p.add_argument('--warmup',type=int,default=60)
p.add_argument('--postwait',type=int,default=30);p.add_argument('--lifecycle',action='store_true')
p.add_argument('--checkpoint-wait',type=int,default=0)
p.add_argument('--focus-probe',action='store_true')
a=p.parse_args()
if not re.fullmatch(r'[a-zA-Z0-9-]+',a.label):p.error('Invalid evidence label')
if (ROOT/'docs/reports/evidence/phase-06'/(a.label+'-live.log')).exists():p.error('Evidence label already used; choose another')
d=Device(6,a.adb,a.serial,a.label+'-device.log')
d.install('--es','ovirix.seed','999','--es','ovirix.diagnostics','1')
d.check('Success' in d.run('install','-r',str(ROOT/'input-tests/build/outputs/apk/debug/input-tests-debug.apk')),'Input-only test APK installed')
if a.route:
    d.run('shell','run-as',PACKAGE,'mkdir','-p','files')
    command=d.base+['shell',shlex.join(['run-as',PACKAGE,'sh','-c','cat > files/qualification-route.csv'])]
    result=subprocess.run(command,input=a.route.read_text(),text=True,capture_output=True,check=True)
    with d.transcript.open('a') as f:f.write('Route copied to own filesDir: '+str(a.route)+' SHA256='+hashlib.sha256(a.route.read_bytes()).hexdigest()+'\n')
command=d.base+['shell','am','instrument','-w','--no-hidden-api-checks','-e','mode','guided' if a.route else 'curved','-e','seed',a.seed,'-e','warmup',str(a.warmup*1000),'-e','duration',str(a.seconds*1000),'-e','postwait',str(a.postwait*1000)]
command+=['-e','checkpoint_wait',str(a.checkpoint_wait*1000)]
if a.focus_probe:command+=['-e','focus_probe','1']
for name in ('position','look'):
    value=getattr(a,name)
    if value:command+=['-e',name,value]
command+=['com.gaspardkirira.ovirix.inputtests/org.ovirix.test.NativeInputInstrumentation']
with d.transcript.open('a') as f:f.write('$ '+shlex.join(command)+'\n')
live=d.evidence/(a.label+'-live.log');out=d.evidence/(a.label+'-instrumentation.log')
samples=[];checkpoints=set();captured=False;lifecycle_done=False;start=time.monotonic();last_sample=-30
with live.open('w') as file,out.open('w') as output:
    collector=subprocess.Popen(d.base+['logcat','-b','main','-v','threadtime','-T',d.start_time,'Ovirix:V','OvirixTest:V','*:S'],stdout=file,stderr=subprocess.STDOUT)
    process=subprocess.Popen(command,stdout=output,stderr=subprocess.STDOUT)
    try:
        while process.poll() is None:
            time.sleep(2)
            elapsed=time.monotonic()-start
            if elapsed>a.seconds+a.warmup+a.postwait+90:raise RuntimeError('Instrumentation exceeded wall clock limit')
            logs=live.read_text()
            if 'Qualification failed' in logs:continue # retain Java failure/result
            # Instrumentation normally closes its target at finish. Only an
            # unexpected foreground loss during the actual route is a failure.
            if elapsed>10 and 'QUALIFICATION exploration end;' not in logs and not d.foreground():
                raise RuntimeError('Ovirix lost foreground during qualification')
            if elapsed-last_sample>=30:
                last_sample=elapsed
                memory=d.run('shell','dumpsys','meminfo',PACKAGE,record=False)
                thermal=d.run('shell','dumpsys','thermalservice',record=False)
                (d.evidence/f'{a.label}-memory-{len(samples):03d}.log').write_text(memory)
                (d.evidence/f'{a.label}-thermal-{len(samples):03d}.log').write_text(thermal)
                pss=re.search(r'TOTAL PSS:\s*(\d+)',memory);status=re.search(r'Thermal Status:\s*(\d+)',thermal)
                samples.append({'elapsed_s':round(elapsed,3),'pss_kib':int(pss[1]) if pss else None,'thermal_status':int(status[1]) if status else None})
                if status and int(status[1])>=3:
                    (d.evidence/(a.label+'-observations.json')).write_text(json.dumps({
                        'complete':False,'stop_reason':'Android thermal status at least severe (3); cooling required',
                        'memory_thermal_samples':samples,
                        'apk_sha256':hashlib.sha256((ROOT/'app/build/outputs/apk/debug/app-debug.apk').read_bytes()).hexdigest()
                    },indent=2)+'\n')
                    raise RuntimeError('Severe Android thermal state; stopping only Ovirix and preserving observations')
                perf=next((s for s in reversed(logs.splitlines()) if 'Perf:' in s),'no Perf yet')
                player=next((s for s in reversed(logs.splitlines()) if 'Player:' in s),'no player yet')
                print(a.label,samples[-1],perf,player,flush=True)
            for name in re.findall(r'QUALIFICATION waypoint checkpoint; name=([A-Za-z0-9-]+)',logs):
                if name not in checkpoints:
                    checkpoints.add(name);d.capture(a.label+'-'+name+'.png')
            if 'QUALIFICATION exploration end;' in logs and not captured:
                captured=True;d.pid=d.run('shell','pidof',PACKAGE).strip();d.capture(a.label+'-end.png')
                if a.lifecycle:
                    d.lifecycle();lifecycle_done=True;d.capture(a.label+'-resumed.png')
        process.wait(timeout=5)
    finally:
        if process.poll() is None:
            # Only stop this authorized test/app, never send fallback global gestures.
            d.run('shell','am','force-stop','com.gaspardkirira.ovirix.inputtests')
            d.run('shell','am','force-stop',PACKAGE)
            process.terminate();process.wait(timeout=10)
        collector.terminate();collector.wait(timeout=5)
logs=live.read_text();result=out.read_text()
d.check('PASS: native queue ' in result and 'completed' in result,'Instrumentation reports completed exploration')
d.check('QUALIFICATION exploration end;' in logs,'Completed real-input exploration marker retained')
d.check(not re.search(r'\bE Ovirix\b|EGL error:|OpenGL error:|; FAIL|Qualification failed',logs),'No application/graphics errors during route')
exits=d.run('shell','dumpsys','activity','exit-info',PACKAGE)
d.check(not re.search(r'reason=\d+ \((?:CRASH|CRASH_NATIVE|ANR)\)',exits),'No crash/ANR in exit history')
summary={'seed_argument':a.seed,'route':str(a.route) if a.route else 'curved-rebased','apk_sha256':hashlib.sha256((ROOT/'app/build/outputs/apk/debug/app-debug.apk').read_bytes()).hexdigest(),'wall_seconds':time.monotonic()-start,'memory_thermal_samples':samples,'lifecycle_completed':lifecycle_done,'captured':captured,'checkpoints':sorted(checkpoints)}
(d.evidence/(a.label+'.json')).write_text(json.dumps(summary,indent=2)+'\n')
print('PASS: route evidence collected; analyze actual motion and FPS intervals separately',flush=True)
