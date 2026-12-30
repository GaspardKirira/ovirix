#!/usr/bin/env python3
"""Offline launch, owned Activity destruction and normal phase-6 handoff.

Run only after performance/scene qualification. Airplane state is restored even
on a failed test. No gestures are delivered outside Ovirix's private InputQueue.
"""
import argparse
import hashlib
import json
import re
import subprocess
import time
from device_support import Device, ROOT, PACKAGE, COMPONENT
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--adb',default='adb');p.add_argument('--serial',required=True);p.add_argument('--label',required=True)
a=p.parse_args()
if not re.fullmatch('[A-Za-z0-9-]+',a.label):p.error('Invalid label')
e=ROOT/'docs/reports/evidence/phase-06'
if (e/(a.label+'.json')).exists() or (e/(a.label+'-offline-live.log')).exists():p.error('Choose an unused label')
d=Device(6,a.adb,a.serial,a.label+'-device.log')
state={'stage':'running','apk_sha256':hashlib.sha256((ROOT/'app/build/outputs/apk/debug/app-debug.apk').read_bytes()).hexdigest()}
def save(): (e/(a.label+'.json')).write_text(json.dumps(state,indent=2)+'\n')
def owner_preferences():
    return {name:d.run('shell','settings','get',scope,name).strip()
            for scope,name in (('global','stay_on_while_plugged_in'),
                               ('system','screen_brightness_mode'),
                               ('system','screen_brightness'))}
def thermal_checkpoint(name):
    raw=d.run('shell','dumpsys','thermalservice',record=False)
    (e/(a.label+'-thermal-'+name+'.log')).write_text(raw)
    match=re.search(r'Thermal Status:\s*(\d+)',raw)
    d.check(match is not None,'Thermal state readable: '+name)
    status=int(match[1]);state.setdefault('thermal_checkpoints',[]).append({'name':name,'status':status})
    save()
    if status>=3:
        for package in ('com.gaspardkirira.ovirix.inputtests',PACKAGE):
            d.run('shell','am','force-stop',package)
        raise RuntimeError('Severe thermal state at handoff; Ovirix stopped for cooling')
def instrument(name,extras):
    since=d.run('shell','date','+%m-%d %H:%M:%S.000').strip()
    with (e/(a.label+'-'+name+'-live.log')).open('w') as log:
        collector=subprocess.Popen(d.base+['logcat','-v','threadtime','-T',since,'Ovirix:V','OvirixTest:V','*:S'],stdout=log,stderr=subprocess.STDOUT)
        try:
            result=d.run('shell','am','instrument','-w','--no-hidden-api-checks',*extras,'com.gaspardkirira.ovirix.inputtests/org.ovirix.test.NativeInputInstrumentation',timeout=180)
            (e/(a.label+'-'+name+'-instrumentation.log')).write_text(result)
            time.sleep(1)
        finally:collector.terminate();collector.wait(timeout=5)
    text=(e/(a.label+'-'+name+'-live.log')).read_text()
    d.check('PASS:' in result and 'Qualification failed' not in text,'Instrumentation passed: '+name)
    d.check(not re.search(r'\bE Ovirix(?:Test)?\b|EGL error:|OpenGL error:|; FAIL',text),'No application/graphics errors: '+name)
    return text

d.install('--es','ovirix.seed','999')
thermal_checkpoint('initial')
state['owner_preferences_initial']=owner_preferences()
d.check('Success' in d.run('install','-r',str(ROOT/'input-tests/build/outputs/apk/debug/input-tests-debug.apk')),'Own input test APK installed')
initial=d.run('shell','settings','get','global','airplane_mode_on').strip()
d.check(initial in ('0','1'),'Airplane state readable')
state.update(airplane_initial=initial,airplane_restore_required=True);save()
try:
    if initial!='1':d.run('shell','cmd','connectivity','airplane-mode','enable')
    d.check(d.run('shell','settings','get','global','airplane_mode_on').strip()=='1','Airplane mode confirmed before cold launch')
    text=instrument('offline',['-e','mode','curved','-e','seed','999','-e','warmup','60000','-e','duration','45000','-e','postwait','2000'])
    d.check('QUALIFICATION exploration begin;' in text and 'QUALIFICATION exploration end;' in text,'Offline real-input exploration completed')
    d.check('C++20 proof: __cplusplus=202002;' in text,'Offline native C++20 execution')
    state['offline_completed']=True
    thermal_checkpoint('after-offline')
finally:
    if d.run('shell','settings','get','global','airplane_mode_on').strip()!=initial:
        d.run('shell','cmd','connectivity','airplane-mode','enable' if initial=='1' else 'disable')
    state['airplane_restored']=d.run('shell','settings','get','global','airplane_mode_on').strip()==initial
    state['airplane_restore_required']=not state['airplane_restored'];save()
    d.check(state['airplane_restored'],'Original airplane state restored')
text=instrument('destroy',['-e','mode','finish','-e','seed','999','-e','warmup','60000'])
for marker in ('Terrain GL resources released:','Native application paused','Native application destroyed','QUALIFICATION owned activity destroyed'):
    d.check(marker in text,'Normal destruction marker: '+marker)
state['normal_destruction_completed']=True;save()
thermal_checkpoint('after-destruction')
d.check('Success' in d.run('uninstall','com.gaspardkirira.ovirix.inputtests'),'Only qualification test APK removed')
d.run('shell','am','force-stop',PACKAGE)
d.start_time=d.run('shell','date','+%m-%d %H:%M:%S.000').strip()
# The owner's normal session uses the game's random seed selection. Fixed
# seeds remain explicit qualification fixtures, not a forced player world.
d.launch('--es','ovirix.diagnostics','0')
d.wait('Frame presented:');d.pid=d.run('shell','pidof',PACKAGE).strip()
print('Normal game settling with diagnostics disabled',flush=True)
time.sleep(60)
thermal_checkpoint('ready')
d.require_foreground();d.capture(a.label+'-ready.png');d.finish()
logs=d.logs();(e/(a.label+'-normal-live.log')).write_text(logs)
normal_seed=re.search(r'World: generator=\d+ seed=(\d+)',logs)
d.check(normal_seed is not None,'Normal random world seed recorded for reproduction')
state['normal_random_seed']=normal_seed[1]
d.check('Perf:' not in logs and 'Player:' not in logs,'Development performance logs disabled')
d.check('World bootstrap:' not in logs,'Startup diagnostic fingerprint disabled')
launcher=d.run('shell','cmd','package','resolve-activity','--brief','-a','android.intent.action.MAIN','-c','android.intent.category.LAUNCHER',PACKAGE)
d.check(COMPONENT in launcher,'Ovirix launcher activity resolves')
state.update(stage='technical checks passed; owner visual review pending',final_pid=d.pid,launcher=COMPONENT,final_airplane_state=d.run('shell','settings','get','global','airplane_mode_on').strip(),diagnostics_enabled=False,ready_screenshot=a.label+'-ready.png')
state['owner_preferences_final']=owner_preferences()
state['owner_preferences_preserved']=state['owner_preferences_initial']==state['owner_preferences_final']
save()
d.check(state['owner_preferences_preserved'],'Owner Stay Awake and brightness preferences preserved')
save();print('PASS: final normal Ovirix launch and offline/destruction checks',flush=True)
