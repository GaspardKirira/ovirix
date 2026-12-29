#!/usr/bin/env python3
"""Install and exercise phase 1 on one explicitly selected Android device."""
import argparse
from datetime import datetime, timezone
from pathlib import Path
import re
import shlex
import subprocess
import time
import xml.etree.ElementTree as ET

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--serial', required=True)
parser.add_argument('--adb', default='adb')
parser.add_argument('--evidence-dir', type=Path,
                    help='Override output directory to preserve historical phase 1 evidence')
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
evidence = args.evidence_dir or root / 'docs/reports/evidence/phase-01'
evidence.mkdir(parents=True, exist_ok=True)
package = 'com.gaspardkirira.ovirix'
component = package + '/android.app.NativeActivity'
apk = root / 'app/build/outputs/apk/debug/app-debug.apk'
transcript = evidence / 'device-tests.log'
transcript.write_text('Phase 1 device test: ' + datetime.now(timezone.utc).isoformat() + '\n')


def run(*parts, record=True):
    # adb shell joins its arguments before invoking the device shell. Quote
    # them once for that shell, including the timestamp format containing a space.
    forwarded = ['shell', shlex.join(parts[1:])] if parts[0] == 'shell' else list(parts)
    command = [args.adb, '-s', args.serial, *forwarded]
    result = subprocess.run(command, text=True, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, timeout=60)
    if record:
        with transcript.open('a') as out:
            out.write('\n$ ' + shlex.join(command) + '\n' + result.stdout)
            out.write(f'\n[exit={result.returncode}]\n')
    result.check_returncode()
    return result.stdout


def require(condition, description):
    if not condition:
        raise RuntimeError(description)
    with transcript.open('a') as out:
        out.write('PASS: ' + description + '\n')
    print('PASS:', description, flush=True)


def launch(*flags):
    output = run('shell', 'am', 'start', '-W', *flags, '-n', component)
    require('Status: ok' in output and 'Error:' not in output, 'activity launch ' + ' '.join(flags))
    time.sleep(2)


def pid():
    value = run('shell', 'pidof', package).strip()
    require(bool(re.fullmatch(r'\d+', value)), 'application process active: ' + value)
    return value


def native_logs():
    return run('logcat', '-b', 'main', '-d', '-v', 'threadtime', '-T', start_time,
               'Ovirix:I', '*:S', record=False)


def await_message(message, count=1):
    for _ in range(30):
        output = native_logs()
        if output.count(message) >= count:
            return output
        time.sleep(0.2)
    raise RuntimeError('Missing native log: ' + message)


require(run('get-state').strip() == 'device', 'device connected and authorized')
require(run('shell', 'getprop', 'ro.product.model').strip() == 'Pixel 6 Pro', 'Pixel 6 Pro selected')
require(run('shell', 'getprop', 'ro.product.cpu.abi').strip() == 'arm64-v8a', 'ARM64 device')
run('shell', 'getprop', 'ro.build.version.sdk')
run('shell', 'getconf', 'PAGESIZE')
run('shell', 'input', 'keyevent', 'KEYCODE_WAKEUP')
run('shell', 'wm', 'dismiss-keyguard')
require('Success' in run('install', '-r', str(apk)), 'debug APK installed')
resolved = run('shell', 'cmd', 'package', 'resolve-activity', '--brief',
               '-a', 'android.intent.action.MAIN', '-c', 'android.intent.category.LAUNCHER', package)
require(component in resolved, 'launcher entry resolves to NativeActivity')
run('shell', 'dumpsys', 'package', package)

# Verify the actual Pixel Launcher app drawer, rather than manifest presence alone.
run('shell', 'input', 'keyevent', 'KEYCODE_HOME')
time.sleep(1)
dimensions = run('shell', 'dumpsys', 'window', 'displays', record=False)
current_sizes = re.findall(r'\bcur=(\d+)x(\d+)', dimensions)
require(bool(current_sizes), 'current display dimensions available')
width, height = map(int, current_sizes[0])
with transcript.open('a') as out:
    out.write(f'Current display for launcher gestures: {width}x{height}\n')
run('shell', 'input', 'swipe', str(width // 2), str(height * 9 // 10),
    str(width // 2), str(height // 4), '500')
time.sleep(2)
nodes = []
for _ in range(12):
    run('shell', 'uiautomator', 'dump', '/data/local/tmp/ovirix-phase1-launcher.xml')
    ui = run('shell', 'cat', '/data/local/tmp/ovirix-phase1-launcher.xml', record=False)
    nodes = [node.attrib for node in ET.fromstring(ui).iter('node')
             if node.get('package') == 'com.google.android.apps.nexuslauncher'
             and (node.get('text') == 'Ovirix' or node.get('content-desc') == 'Ovirix')]
    if nodes:
        break
    run('shell', 'input', 'swipe', str(width // 2), str(height * 4 // 5),
        str(width // 2), str(height // 3), '400')
    time.sleep(0.5)
require(bool(nodes), 'Ovirix visible in Pixel Launcher app drawer')
(evidence / 'launcher-ovirix.txt').write_text(str(nodes) + '\n')
run('shell', 'rm', '/data/local/tmp/ovirix-phase1-launcher.xml')

run('shell', 'am', 'force-stop', package)
start_time = run('shell', 'date', '+%m-%d %H:%M:%S.000').strip()
launch()
first_pid = pid()
await_message('Native application resumed')
require('C++20 proof: __cplusplus=202002;' in native_logs() and 'PASS' in native_logs(),
        'C++20 runtime proof executed on phone')

# Home pauses; relaunch resumes the same live process and activity.
run('shell', 'input', 'keyevent', 'KEYCODE_HOME')
await_message('Native application paused')
launch()
require(pid() == first_pid, 'Home/resume retains process')
await_message('Native application resumed', 2)

# Drain real input events, then exercise the platform Back behaviour.
run('shell', 'input', 'tap', str(min(width, height) // 2), str(min(width, height) // 2))
run('shell', 'input', 'keyevent', 'KEYCODE_BACK')
await_message('Native application paused', 2)
launch()
await_message('Native application resumed', 3)

# Android may background a launcher root on Back. Clear its task explicitly to
# request a framework destruction; force-stop would not prove onDestroy.
before_clear = native_logs()
# Intent flags: FLAG_ACTIVITY_NEW_TASK | FLAG_ACTIVITY_CLEAR_TASK.
launch('-f', '0x10008000')
await_message('Native application destroyed', before_clear.count('Native application destroyed') + 1)
await_message('Native application started', before_clear.count('Native application started') + 1)
final_pid = pid()
activities = run('shell', 'dumpsys', 'activity', 'activities', package, record=False)
windows = run('shell', 'dumpsys', 'window', 'windows', record=False)
require(any(package in line and 'topResumedActivity=' in line
            for line in activities.splitlines()), 'Ovirix is the resumed foreground activity')
require(' land ' in activities, 'landscape configuration observed')
with transcript.open('a') as out:
    out.write('\nSelected dumpsys activity/window evidence:\n')
    out.write('\n'.join(line for line in activities.splitlines()
                        if package in line or 'CurrentConfiguration=' in line) + '\n')
    out.write('\n'.join(line for line in windows.splitlines()
                        if 'mCurrentFocus=' in line or 'mFocusedApp=' in line) + '\n')
time.sleep(6)
require(pid() == final_pid, 'process remains alive after observation')
logs = native_logs()
(evidence / 'native-logcat.log').write_text(logs)
require('FAIL' not in logs and all(message in logs for message in (
    'Native application started', 'Native application resumed',
    'Native application paused', 'Native application destroyed')),
    'all four native lifecycle messages captured')

crashes = ''
for process_id in sorted({first_pid, final_pid}):
    crashes += run('logcat', '-b', 'crash', '-d', '-v', 'threadtime',
                   '-T', start_time, '--pid=' + process_id)
(evidence / 'crash-logcat.log').write_text(crashes or '(no crash entries)\n')
require(not re.search(r'Fatal signal|FATAL EXCEPTION|Abort message|backtrace:', crashes),
        'no native crash or fatal exception in tested process crash buffers')
exit_info = run('shell', 'dumpsys', 'activity', 'exit-info', package)
require(not re.search(r'reason=\d+ \((?:CRASH|CRASH_NATIVE|ANR)\)', exit_info),
        'no crash or ANR in recorded application exit history')
print('Phase 1 device scenarios completed. Application left running.', flush=True)
