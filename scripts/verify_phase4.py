#!/usr/bin/env python3
import argparse
import re
import time
from device_support import Device,ROOT

p=argparse.ArgumentParser();p.add_argument('--serial',required=True);p.add_argument('--adb',default='adb');args=p.parse_args()
d=Device(4,args.adb,args.serial)
def driver(scenario,duration=None):
    d.require_foreground()
    parts=['shell','env','CLASSPATH=/data/local/tmp/ovirix-touch-driver.jar','app_process','/','org.ovirix.test.TouchDriver',scenario,'3120','1440']
    parts.extend([str(duration or 3200),str(d.target_uid())])
    result=d.run(*parts);d.check('PASS injected Android touch scenario' in result,'actual touch injection: '+scenario)
def state():
    matches=re.findall(r'Player: pos=([-.\d]+),([-.\d]+),([-.\d]+) yaw=([-.\d]+) pitch=([-.\d]+) ground=(\d+) jumps=(\d+) landings=(\d+) walls=(\d+)',d.logs())
    if not matches:raise RuntimeError('No player diagnostics')
    return tuple(map(float,matches[-1]))
try:
    d.install();d.wait('Player:');d.run('push',str(ROOT/'build/touch/touch-driver.jar'),'/data/local/tmp/ovirix-touch-driver.jar')
    time.sleep(.5);d.capture('controller-start.png')
    driver('walk');time.sleep(1.1);wall=state()
    d.check(wall[2]>=-2.71 and wall[8]>0,'actual walk stops against stone wall')
    driver('multi');time.sleep(1.2);multi=state()
    d.check('pointers=4' in d.logs(),'four simultaneous pointer events received by NativeActivity')
    d.check(multi[0]>wall[0]+.4 and abs(multi[3]-wall[3])>.2,'simultaneous diagonal movement and camera rotation')
    d.check(multi[6]>=1 and 'run=1' in d.logs(),'jump and run delivered during multitouch')
    d.capture('controller-after-multitouch.png')
    driver('jump');time.sleep(1.1);jumped=state()
    d.check(jumped[6]>multi[6] and jumped[7]>multi[7] and jumped[5]==1,'jump, gravity and landing observed on phone')
    driver('cancel');time.sleep(1.1)
    d.check('Touch cancelled' in d.logs() and 'move=0.00,0.00 run=0' in d.logs(),'Android ACTION_CANCEL resets input')
    d.check('Target: block=' in d.logs() and 'face=' in d.logs(),'voxel raycast reports target and face')
    d.lifecycle();time.sleep(.5);d.capture('controller-after-resume.png')
    d.check('Input reset on focus loss' in d.logs(),'focus loss clears active input state')
    d.finish()
finally:
    if d.start_time:(d.evidence/'native-logcat.log').write_text(d.logs())
