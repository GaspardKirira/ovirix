#!/usr/bin/env python3
"""Run the phase-6 CPU suites on ARM64 outside presentation benchmarks."""
import argparse
import hashlib
import json
import re
from pathlib import Path
from device_support import Device, ROOT

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--adb', default='adb')
p.add_argument('--serial', required=True)
p.add_argument('--host-log', default='volume-final-host.log', help='Matching current CPU suite evidence filename')
a = p.parse_args()
e = ROOT / 'docs/reports/evidence/phase-06'
d = Device(6, a.adb, a.serial, 'android-final-cpu-device.log')
d.check(d.run('get-state').strip() == 'device', 'ADB authorized for ARM CPU tests')
thermal = d.run('shell', 'dumpsys', 'thermalservice')
status = re.search(r'Thermal Status:\s*(\d+)', thermal)
d.check(status is not None and int(status[1]) < 3, 'Thermal condition below severe before CPU tests')
hashes = {}
for name in ('core_tests', 'terrain_tests'):
    binary = ROOT / 'build/ndk-tests' / name
    target = '/data/local/tmp/ovirix-phase06-' + name
    hashes[name] = hashlib.sha256(binary.read_bytes()).hexdigest()
    d.run('push', str(binary), target)
    d.run('shell', 'chmod', '755', target)
    text = d.run('shell', 'nice', '-n', '10', target, timeout=180)
    (e / ('android-final-' + name + '.log')).write_text(text)
    d.check('PASS phase' in text and 'Assertion' not in text, 'ARM CPU suite completed: ' + name)
    d.run('shell', 'rm', target)

def fingerprints(text):
    return {
        'terrain': re.findall(r'seed=(\d+) min=(\d+) max=(\d+) survey=(\d+) bootstrap=(\d+) safe_spawn=([^\n]+?) bounded', text),
        'lod': re.findall(r'LOD fingerprint key=([^ ]+) value=(\d+)', text),
        'texture': re.findall(r'Original texture pixel fingerprint=(\d+) bytes=(\d+)', text),
    }

host = fingerprints((e / a.host_log).read_text())
arm = fingerprints((e / 'android-final-terrain_tests.log').read_text())
d.check(len(host['terrain']) == 3 and len(host['lod']) == 4 and len(host['texture']) == 1,
        'All expected host reference fingerprints present')
d.check(host == arm, 'All terrain, LOD and texture reference fingerprints match Linux and ARM64')
result = {'all_reference_fingerprints_match': True, 'host': host, 'arm64': arm,
          'host_log': a.host_log,
          'arm64_test_executable_sha256': hashes,
          'scope': 'CPU tests; run outside presentation benchmarks; no claim of GPU sanitizer coverage'}
(e / 'cross-platform-final.json').write_text(json.dumps(result, indent=2) + '\n')
print('PASS: ARM64 CPU suites and cross-platform reference fingerprints')
