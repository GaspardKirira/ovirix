#!/usr/bin/env python3
"""Read battery/USB observations; never reset stats or change power settings."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess
import time

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--adb', required=True)
p.add_argument('--serial', required=True)
p.add_argument('--phase', type=int, required=True)
p.add_argument('--label', required=True)
p.add_argument('--samples', type=int, default=20)
p.add_argument('--interval', type=int, default=60)
a = p.parse_args()
if not re.fullmatch('[A-Za-z0-9-]+', a.label) or not 6 <= a.phase <= 10:
    p.error('Invalid phase or label')
if a.samples < 1 or a.interval < 30:
    p.error('Use a finite sample count and at least thirty seconds between samples')
root = Path(__file__).resolve().parents[1]
folder = root / f'docs/reports/evidence/phase-{a.phase:02d}'
folder.mkdir(parents=True, exist_ok=True)
target = folder / (a.label+'-battery.jsonl')
if target.exists():
    p.error('Evidence already exists')
metadata = {
    'apk_sha256': hashlib.sha256((root/'app/build/outputs/apk/debug/app-debug.apk').read_bytes()).hexdigest(),
    'scope': 'battery and USB observations; not isolated game power or an unplugged battery-life benchmark',
    'settings_changed': False,
    'sysfs_units': 'raw kernel power_supply values; no inferred current sign or energy attribution',
}
(folder/(a.label+'-battery-metadata.json')).write_text(json.dumps(metadata, indent=2)+'\n')
base = [a.adb, '-s', a.serial]
with target.open('w') as output:
    for i in range(a.samples):
        command = ['dumpsys', 'battery']
        result = subprocess.run(base+['shell', shlex.join(command)], capture_output=True, text=True, timeout=15)
        row = {'host_epoch': time.time(), 'sample': i, 'dumpsys_battery': result.stdout,
               'read_exit_code': result.returncode, 'sysfs_raw': {}}
        for name in ('current_now', 'voltage_now', 'charge_counter'):
            result = subprocess.run(base+['shell', 'cat /sys/class/power_supply/battery/'+name],
                                    capture_output=True, text=True, timeout=10)
            row['sysfs_raw'][name] = {'exit_code': result.returncode,
                                     'value': result.stdout.strip() if result.returncode == 0 else None}
        output.write(json.dumps(row, separators=(',', ':'))+'\n')
        output.flush()
        print('Battery observation', i+1, '/', a.samples, flush=True)
        if i+1 < a.samples:
            time.sleep(a.interval)
