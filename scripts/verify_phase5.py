#!/usr/bin/env python3
"""Qualify phase 5 on-device using MotionEvents in Ovirix's own native InputQueue.

The separate instrumentation APK never injects events through InputManager.
Hidden API access is scoped to the instrumented test process, not a device setting.
"""
import argparse
from datetime import datetime, timezone
import json
import math
from pathlib import Path
import re
import shlex
import shutil
import statistics
import subprocess
import time
from device_support import Device, ROOT, PACKAGE

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--serial', required=True)
parser.add_argument('--adb', default='adb')
parser.add_argument('--seconds', type=int, default=180)
parser.add_argument('--resume-qualification', action='store_true')
args = parser.parse_args()
if args.seconds < 15:
    parser.error('--seconds must be at least 15')

# Preserve actual failed/partial experiments before replacing the current evidence.
evidence = ROOT / 'docs/reports/evidence/phase-05'
if (evidence / 'device-tests.log').exists():
    stamp = datetime.now(timezone.utc).strftime('%Y%m%d-%H%M%S')
    archive = evidence / 'attempts' / ('before-run-' + stamp)
    archive.mkdir(parents=True, exist_ok=True)
    for path in evidence.iterdir():
        if path.is_file() and path.suffix in ('.log', '.json', '.png', '.txt'):
            shutil.copy2(path, archive / path.name)

d = Device(5, args.adb, args.serial)
runner = 'com.gaspardkirira.ovirix.inputtests/org.ovirix.test.NativeInputInstrumentation'
process_ids = set()
collector = None
collector_file = None
process = None
airplane_changed = False
initial_airplane = '0'


def flags(seed='424242', diagnostics='1'):
    return ['--es', 'ovirix.seed', seed, '--es', 'ovirix.distance', '2',
            '--es', 'ovirix.diagnostics', diagnostics]


def restart(seed='424242', diagnostics='1'):
    d.run('shell', 'am', 'force-stop', PACKAGE)
    d.launch(*flags(seed, diagnostics))
    d.pid = d.run('shell', 'pidof', PACKAGE).strip()
    d.check(d.pid.isdigit(), 'standalone native process active: ' + d.pid)
    process_ids.add(d.pid)
    for _ in range(60):
        logs = d.run('logcat', '-d', '-v', 'threadtime', '-T', d.start_time,
                     '--pid=' + d.pid, 'Ovirix:V', '*:S', record=False)
        if 'Frame presented:' in logs:
            return logs
        time.sleep(.2)
    raise RuntimeError('No presentation from restarted process')


def instrument_command(duration, warmup=6000, postwait=0):
    return d.base + ['shell', shlex.join([
        'am', 'instrument', '-w', '--no-hidden-api-checks',
        '-e', 'seed', '424242', '-e', 'distance', '2',
        '-e', 'duration', str(duration), '-e', 'warmup', str(warmup),
        '-e', 'postwait', str(postwait), runner])]


def test_logs():
    return d.run('logcat', '-b', 'main', '-d', '-v', 'threadtime', '-T', d.start_time,
                 'Ovirix:V', 'OvirixTest:V', '*:S', record=False)


def profile_text():
    return (evidence / 'profile-live.log').read_text()


try:
    d.install(*flags())
    process_ids.add(d.pid)
    d.check('fingerprint=1042162865458043970' in d.logs(), 'bootstrap matches acquired CPU reference')
    if not args.resume_qualification:
        initial = re.findall(r'World bootstrap: chunks=54 fingerprint=(\d+)', d.logs())[-1]
        repeated = restart()
        d.check(re.findall(r'fingerprint=(\d+)', repeated)[-1] == initial, 'same seed reproduces bootstrap')
        different = restart('999')
        d.check(re.findall(r'fingerprint=(\d+)', different)[-1] != initial, 'different seed changes bootstrap')
        d.run('shell', 'am', 'force-stop', PACKAGE)
        d.launch('-f', '0x10008000')
        time.sleep(2)
        d.pid = d.run('shell', 'pidof', PACKAGE).strip()
        process_ids.add(d.pid)
        random_log = d.run('logcat', '-d', '-T', d.start_time, '--pid=' + d.pid, 'Ovirix:V', '*:S', record=False)
        random_seed = re.findall(r'World: generator=1 seed=(\d+)', random_log)[-1]
        d.check(random_seed not in ('424242', '999'), 'unprovided seed is generated at runtime')
        restart()
    time.sleep(3)
    d.capture('procedural-world.png')
    test_apk = ROOT / 'input-tests/build/outputs/apk/debug/input-tests-debug.apk'
    d.check(test_apk.exists(), 'separate input instrumentation APK built')
    d.check('Success' in d.run('install', '-r', str(test_apk)), 'input instrumentation installed')

    collector_file = (evidence / 'profile-live.log').open('w')
    collector = subprocess.Popen(d.base + ['logcat', '-b', 'main', '-v', 'threadtime',
        '-T', d.start_time, 'Ovirix:V', 'OvirixTest:V', '*:S'],
        stdout=collector_file, stderr=subprocess.STDOUT)
    driver_file = (evidence / 'touch-exploration.log').open('w')
    command = instrument_command(args.seconds * 1000, postwait=30000)
    with d.transcript.open('a') as out:
        out.write('\n$ ' + shlex.join(command) + '\n')
    process = subprocess.Popen(command, stdout=driver_file, stderr=subprocess.STDOUT)
    launch_time = time.monotonic()
    start = None
    snapshots = []
    benchmark_pid = None
    while True:
        logs = profile_text()
        if 'QUALIFICATION exploration begin;' in logs and start is None:
            start = time.monotonic()
            d.require_foreground()
            d.pid = d.run('shell', 'pidof', PACKAGE).strip()
            process_ids.add(d.pid)
            benchmark_pid = d.pid
        if 'QUALIFICATION exploration end;' in logs:
            break
        if process.poll() is not None:
            raise RuntimeError('Native queue exploration failed: ' + (evidence / 'touch-exploration.log').read_text())
        if time.monotonic() - launch_time > args.seconds + 50:
            raise RuntimeError('Native queue exploration timeout')
        if start is not None:
            if not d.foreground():
                raise RuntimeError('Ovirix lost foreground during exploration')
            elapsed = time.monotonic() - start
            if not snapshots or elapsed - snapshots[-1]['elapsed'] >= 15:
                mem = d.run('shell', 'dumpsys', 'meminfo', PACKAGE, record=False)
                (evidence / f'memory-{len(snapshots):02d}.log').write_text(mem)
                match = re.search(r'TOTAL PSS:\s*(\d+)', mem) or re.search(r'^\s*TOTAL\s+(\d+)', mem, re.M)
                snapshots.append({'elapsed': round(elapsed, 2), 'pss_kib': int(match.group(1)) if match else None})
                print(f'Exploration: {elapsed:.0f}/{args.seconds}s; PSS KiB={snapshots[-1]["pss_kib"]}', flush=True)
        time.sleep(2)

    # Input is now released; the instrumentation keeps this world alive briefly.
    d.check(benchmark_pid is not None, 'instrumented world process identified')
    d.capture('exploration-final.png')
    d.lifecycle()
    d.capture('world-after-resume.png')
    process.wait(timeout=45)
    driver_file.close()
    d.check(process.returncode == 0 and 'PASS: native queue exploration completed' in
            (evidence / 'touch-exploration.log').read_text(), 'prolonged native-input exploration completed')
    process = None
    collector.terminate()
    collector.wait(timeout=5)
    collector = None
    collector_file.close()
    collector_file = None
    live = profile_text()
    profile = live.split('QUALIFICATION exploration begin;', 1)[1].split('QUALIFICATION exploration end;', 1)[0]
    fps = [float(value) for value in re.findall(r'Perf: fps=([\d.]+)', profile)]
    resident = [(int(a), int(b)) for a, b in re.findall(r'resident=(\d+) limit=(\d+)', profile)]
    gpu = [int(value) for value in re.findall(r' gpu=(\d+)', profile)]
    centers = set(re.findall(r'center=(-?\d+,-?\d+)', profile))
    unloaded = [int(value) for value in re.findall(r'unloaded=(\d+)', profile)]
    budgets = [(int(a), int(b)) for a, b in re.findall(r'uploads_total=(\d+) presented_total=(\d+)', profile)]
    positions = [tuple(map(float, match)) for match in re.findall(r'Player: pos=([-.\d]+),([-.\d]+),([-.\d]+)', profile)]
    path_length = sum(math.hypot(b[0] - a[0], b[2] - a[2]) for a, b in zip(positions, positions[1:]))
    d.check(len(fps) >= args.seconds // 2, 'sufficient measured FPS windows')
    d.check(bool(resident) and all(a <= b <= 294 for a, b in resident), 'observed CPU residency bounded')
    d.check(bool(gpu) and max(gpu) <= 150, 'GPU chunk cache within configured bound')
    d.check(bool(budgets) and all(a <= 2 * b for a, b in budgets), 'observed transfers respect two meshes per presented frame')
    d.check(len(centers) >= 4 and max(unloaded or [0]) >= 30 and path_length >= 50,
            'actual exploration crosses chunks and unloads data')
    d.check(not re.search(r'\bE Ovirix(?:Test)?\b|EGL error:|OpenGL error:|; FAIL', live),
            'no application, native input or graphics errors in continuous log')
    result = {
        'duration_seconds': args.seconds, 'seed': 424242, 'generator': 1,
        'route': 'MotionEvent -> NativeActivity private InputQueue -> AInputQueue -> TouchControls',
        'benchmark_pid': benchmark_pid, 'fps_windows': len(fps),
        'fps_mean': statistics.mean(fps), 'fps_median': statistics.median(fps),
        'fps_min': min(fps), 'fps_p05': sorted(fps)[int(len(fps) * .05)], 'fps_max': max(fps),
        'all_windows_at_least_30': min(fps) >= 30,
        'centers': sorted(centers), 'path_length_sampled_m': round(path_length, 2),
        'unloaded_max': max(unloaded), 'resident_max': max(a for a, b in resident),
        'gpu_max': max(gpu), 'memory': snapshots,
    }
    for name, pattern in {
        'gen_ms_max_sampled': r'gen_ms=([\d.]+)',
        'mesh_ms_max_sampled': r'mesh_ms=([\d.]+)',
        'upload_ms_max_sampled': r'upload_ms=([\d.]+)',
        'tick_interval_max_ms': r'tick_max_ms=([\d.]+)',
        'tick_p95_max_ms': r'tick_p95_ms=([\d.]+)',
    }.items():
        values = [float(value) for value in re.findall(pattern, profile)]
        result[name] = max(values) if values else None
    (evidence / 'performance.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result, indent=2), flush=True)

    # A fresh instrumented launch verifies the same game code without connectivity.
    initial_airplane = d.run('shell', 'settings', 'get', 'global', 'airplane_mode_on').strip()
    d.check(initial_airplane in ('0', '1'), 'airplane state recorded')
    if initial_airplane == '0':
        airplane_changed = True
        d.run('shell', 'cmd', 'connectivity', 'airplane-mode', 'enable')
    d.check(d.run('shell', 'settings', 'get', 'global', 'airplane_mode_on').strip() == '1', 'airplane mode active')
    command = instrument_command(15000, warmup=2000)
    result_offline = subprocess.run(command, text=True, stdout=subprocess.PIPE,
                                    stderr=subprocess.STDOUT, timeout=40)
    (evidence / 'airplane-exploration.log').write_text(result_offline.stdout)
    d.check(result_offline.returncode == 0 and 'PASS: native queue exploration completed' in result_offline.stdout,
            'cold launch and exploration in airplane mode')
    if airplane_changed:
        d.run('shell', 'cmd', 'connectivity', 'airplane-mode', 'disable')
        airplane_changed = False
    restored = d.run('shell', 'settings', 'get', 'global', 'airplane_mode_on').strip()
    d.check(restored == initial_airplane, 'original airplane state restored')
    (evidence / 'pending-device-restoration.json').write_text(json.dumps({
        'serial': args.serial, 'airplane_mode_initial': initial_airplane,
        'restoration_required': False, 'confirmed_airplane_mode': restored}, indent=2) + '\n')

    # Qualify and leave the ordinary, non-instrumented game for manual play.
    restart(diagnostics='0')
    time.sleep(3)
    d.capture('diagnostics-disabled.png')
    own = d.run('logcat', '-d', '-v', 'threadtime', '-T', d.start_time,
                '--pid=' + d.pid, 'Ovirix:V', '*:S', record=False)
    d.check('Perf:' not in own and 'Frame presented:' in own, 'diagnostics disabled while standalone rendering continues')
    d.finish()
    for pid in sorted(process_ids):
        crash = d.run('logcat', '-b', 'crash', '-d', '-v', 'threadtime', '-T', d.start_time, '--pid=' + pid, record=False)
        (evidence / ('crash-pid-' + pid + '.log')).write_text(crash or '(no entries)\n')
        d.check(not re.search(r'Fatal signal|FATAL EXCEPTION|backtrace:|Abort message', crash), 'no fatal crash in tested PID ' + pid)
    print('Phase 5 qualification complete; standalone Ovirix left active.', flush=True)
finally:
    if process and process.poll() is None:
        # Stop only Ovirix instrumentation, never another application.
        try:
            d.run('shell', 'am', 'force-stop', PACKAGE)
            process.wait(timeout=5)
        except Exception:
            process.terminate()
    if collector:
        collector.terminate()
        collector.wait(timeout=5)
    if collector_file:
        collector_file.close()
    if airplane_changed:
        try:
            d.run('shell', 'cmd', 'connectivity', 'airplane-mode', 'disable' if initial_airplane == '0' else 'enable')
        except Exception as error:
            (evidence / 'pending-device-restoration.json').write_text(json.dumps({
                'serial': args.serial, 'airplane_mode_initial': initial_airplane,
                'restoration_required': True, 'error': str(error)}, indent=2) + '\n')
    if d.start_time:
        try:
            (evidence / 'native-logcat.log').write_text(test_logs())
        except Exception as error:
            (evidence / 'logcat-unavailable.txt').write_text(str(error) + '\n')
