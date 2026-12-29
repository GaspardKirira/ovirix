#!/usr/bin/env python3
import argparse
import re
import time
from device_support import Device

p=argparse.ArgumentParser();p.add_argument('--serial',required=True);p.add_argument('--adb',default='adb');args=p.parse_args()
d=Device(3,args.adb,args.serial)
try:
    d.install();text=d.wait('Voxel renderer ready:')
    d.check('faces=6170 naive=89346' in text,'mesh counts match independently tested CPU scene')
    d.check('depth; CCW culling; six original textures' in text,'indexed voxel renderer initialized')
    time.sleep(1);d.capture('voxels.png')
    d.lifecycle();time.sleep(.5);d.capture('voxels-after-resume.png')
    before=d.logs();d.launch('-f','0x10008000');d.wait('Native application destroyed',before.count('Native application destroyed')+1)
    d.wait('Frame presented:',before.count('Frame presented:')+1)
    d.check('Voxel GL resources released:' in d.logs(),'voxel GL resources released during lifecycle')
    d.finish()
finally:
    if d.start_time:(d.evidence/'native-logcat.log').write_text(d.logs())
