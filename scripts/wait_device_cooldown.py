#!/usr/bin/env python3
"""Bounded passive thermal preflight; controls only the two Ovirix packages."""
import argparse
import json
from pathlib import Path
import re
import subprocess
import time

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--adb', default='adb')
p.add_argument('--serial', required=True)
p.add_argument('--label', required=True)
p.add_argument('--seconds', type=int, default=1800)
p.add_argument('--maximum-status', type=int, default=2)
p.add_argument('--maximum-skin-c', type=float, default=43.0)
a = p.parse_args()
if (not re.fullmatch('[A-Za-z0-9-]+', a.label) or not 60 <= a.seconds <= 3600
        or not 0 <= a.maximum_status <= 2 or not 35 <= a.maximum_skin_c <= 43):
    p.error('Invalid evidence label or deadline')
root = Path(__file__).resolve().parents[1]
folder = root / 'docs/reports/evidence/phase-06'
record = folder / (a.label + '-cooldown.json')
if record.exists():
    p.error('Evidence already exists; preserve previous observations')
base = [a.adb, '-s', a.serial]
def run(*args):
    return subprocess.check_output(base + list(args), text=True, timeout=30)
if run('get-state').strip() != 'device':
    raise SystemExit('Device unavailable')
for package in ('com.gaspardkirira.ovirix.inputtests', 'com.gaspardkirira.ovirix'):
    run('shell', 'am', 'force-stop', package)
result = {'status': 'waiting', 'samples': [], 'started_epoch': time.time(),
          'maximum_status': a.maximum_status, 'maximum_skin_c': a.maximum_skin_c,
          'scope': 'Ovirix stopped; passive HAL readings, no settings changed'}
deadline = time.monotonic() + a.seconds
consecutive = 0
while True:
    raw = run('shell', 'dumpsys', 'thermalservice')
    index = len(result['samples'])
    (folder / f'{a.label}-cooldown-thermal-{index:03d}.log').write_text(raw)
    match = re.search(r'Thermal Status:\s*(\d+)', raw)
    if not match:
        raise SystemExit('Cannot determine Android thermal status')
    status = int(match[1])
    hal = raw.split('Current temperatures from HAL:', 1)[-1].split('Current cooling devices', 1)[0]
    skin_match = re.search(r'Temperature\{mValue=([\d.]+), mType=3, mName=VIRTUAL-SKIN,', hal)
    if not skin_match:
        raise SystemExit('Cannot determine current HAL skin temperature')
    skin = float(skin_match[1])
    result['samples'].append({'epoch': time.time(), 'thermal_status': status, 'current_hal_skin_c': skin})
    consecutive = consecutive + 1 if status <= a.maximum_status and skin <= a.maximum_skin_c else 0
    result['status'] = 'ready' if consecutive >= 2 else 'waiting'
    record.write_text(json.dumps(result, indent=2) + '\n')
    print(a.label, 'thermal_status', status, 'skin_C', skin, result['status'], flush=True)
    if result['status'] == 'ready':
        break
    if time.monotonic() >= deadline:
        result['status'] = 'blocked_thermal'; record.write_text(json.dumps(result, indent=2) + '\n')
        raise SystemExit('Cooldown deadline reached; no new phone load started')
    time.sleep(60)
