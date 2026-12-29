#!/usr/bin/env python3
"""Install and exercise graphics on the Pixel. Temporarily resize and restore its display."""
import argparse
from datetime import datetime, timezone
import hashlib
from pathlib import Path
import re
import shlex
import struct
import subprocess
import time


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--serial', required=True)
parser.add_argument('--adb', default='adb')
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
evidence = root / 'docs/reports/evidence/phase-02'
evidence.mkdir(parents=True, exist_ok=True)
transcript = evidence / 'device-tests.log'
transcript.write_text('Phase 2: ' + datetime.now(timezone.utc).isoformat() + '\n')
package = 'com.gaspardkirira.ovirix'
component = package + '/android.app.NativeActivity'
apk = root / 'app/build/outputs/apk/debug/app-debug.apk'
base = [args.adb, '-s', args.serial]
start_time = None


def run(*parts, record=True):
    forwarded = ['shell', shlex.join(parts[1:])] if parts[0] == 'shell' else list(parts)
    command = base + forwarded
    result = subprocess.run(command, text=True, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, timeout=60)
    if record:
        with transcript.open('a') as out:
            out.write('\n$ ' + shlex.join(command) + '\n' + result.stdout + f'\n[exit={result.returncode}]\n')
    result.check_returncode()
    return result.stdout


def require(condition, description):
    if not condition:
        raise RuntimeError(description)
    with transcript.open('a') as out:
        out.write('PASS: ' + description + '\n')
    print('PASS:', description, flush=True)


def native_logs():
    return run('logcat', '-b', 'main', '-d', '-v', 'threadtime', '-T', start_time,
               'Ovirix:V', '*:S', record=False)


def wait_for(predicate, description):
    for _ in range(60):
        logs = native_logs()
        if predicate(logs):
            require(True, description)
            return logs
        time.sleep(0.2)
    raise RuntimeError('Timed out: ' + description)


def wait_count(message, count):
    return wait_for(lambda logs: logs.count(message) >= count, message + ' count >= ' + str(count))


def launch(*flags):
    result = run('shell', 'am', 'start', '-W', *flags, '-n', component)
    require('Status: ok' in result and 'Error:' not in result, 'am start succeeds')
    # API 37 may briefly return PackageUpdateActivity immediately after install.
    # Require the actual Ovirix activity and its frame, not only am's status.
    for _ in range(30):
        activities = run('shell', 'dumpsys', 'activity', 'activities', record=False)
        if any('topResumedActivity=' in line and component in line for line in activities.splitlines()):
            return
        time.sleep(0.2)
    raise RuntimeError('Ovirix did not become the resumed foreground activity')


def pid():
    result = run('shell', 'pidof', package).strip()
    require(bool(re.fullmatch(r'\d+', result)), 'application process active: ' + result)
    return result


def screenshot(name):
    command = base + ['exec-out', 'screencap', '-p']
    result = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=30, check=True)
    require(result.stdout.startswith(b'\x89PNG\r\n\x1a\n'), 'valid PNG capture: ' + name)
    (evidence / name).write_bytes(result.stdout)
    width, height = struct.unpack('>II', result.stdout[16:24])
    with transcript.open('a') as out:
        out.write('\n$ ' + shlex.join(command) + ' > ' + str(evidence / name) + '\n')
        out.write(f'PNG dimensions: {width}x{height}\n')


def ticks(process_id):
    stat = run('shell', 'run-as', package, 'cat', '/proc/' + process_id + '/stat')
    fields = stat.rsplit(')', 1)[1].split()
    return int(fields[11]) + int(fields[12])  # Linux stat fields 14 and 15.


def dimensions(logs):
    return re.findall(r'Render surface dimensions: (\d+x\d+)', logs)


def save_logs():
    if start_time:
        (evidence / 'native-logcat.log').write_text(native_logs())


require(run('get-state').strip() == 'device', 'device authorized')
require(run('shell', 'getprop', 'ro.product.model').strip() == 'Pixel 6 Pro', 'Pixel 6 Pro selected')
require(run('shell', 'getprop', 'ro.product.cpu.abi').strip() == 'arm64-v8a', 'ARM64 device')
run('shell', 'getprop', 'ro.build.version.sdk')
run('shell', 'input', 'keyevent', 'KEYCODE_WAKEUP')
run('shell', 'wm', 'dismiss-keyguard')
require('Success' in run('install', '-r', str(apk)), 'APK installed')
# Let the API 37 package-update transition finish before the cold launch.
time.sleep(2)
run('shell', 'am', 'force-stop', package)
start_time = run('shell', 'date', '+%m-%d %H:%M:%S.000').strip()
original_size = run('shell', 'wm', 'size')
override = re.search(r'Override size: (\d+x\d+)', original_size)
restore_size = override.group(1) if override else 'reset'
resize_applied = False

try:
    launch()
    process_id = pid()
    wait_count('Frame presented:', 1)
    wait_count('Shader program linked and validated', 1)
    logs = native_logs()
    require('C++20 proof: __cplusplus=202002;' in logs and '; PASS' in logs, 'phase 1 C++20 proof retained')
    require('client_version=3' in logs, 'EGL ES3 context confirmed')
    for label in ('EGL version:', 'GL_VENDOR:', 'GL_RENDERER:', 'GL_VERSION:',
                  'GL_SHADING_LANGUAGE_VERSION:', 'GL_MAX_TEXTURE_SIZE:', 'GL_MAX_VERTEX_ATTRIBS:'):
        require(label in logs, 'device capability captured: ' + label)
    time.sleep(1)
    screenshot('triangle.png')
    initial_dimensions = dimensions(native_logs())[-1]

    for cycle in range(1, 4):
        before = native_logs()
        pause_count = before.count('Native application paused')
        suspended_count = before.count('Graphics suspended:')
        contexts = before.count('EGL context/surface created:')
        frames = before.count('Frame presented:')
        run('shell', 'input', 'keyevent', 'KEYCODE_HOME')
        wait_count('Native application paused', pause_count + 1)
        wait_count('Graphics suspended:', suspended_count + 1)
        time.sleep(0.3)
        paused_frames = native_logs().count('Frame presented:')
        first_ticks = ticks(process_id)
        time.sleep(1.5)
        last_ticks = ticks(process_id)
        require(native_logs().count('Frame presented:') == paused_frames,
                'cycle ' + str(cycle) + ': no rendering while suspended')
        with transcript.open('a') as out:
            out.write(f'Background CPU observation cycle {cycle}: {last_ticks - first_ticks} CPU ticks / 1.5 s\n')
        launch()
        wait_count('EGL context/surface created:', contexts + 1)
        wait_count('Frame presented:', frames + 1)
        require(pid() == process_id, 'cycle ' + str(cycle) + ': same process resumes')
    time.sleep(1)
    screenshot('triangle-after-resumes.png')

    # Event-driven rendering should also settle when the foreground is static.
    time.sleep(1)
    idle_frames = native_logs().count('Frame presented:')
    first_ticks = ticks(process_id)
    time.sleep(2)
    last_ticks = ticks(process_id)
    require(native_logs().count('Frame presented:') == idle_frames, 'no continuous foreground render loop')
    with transcript.open('a') as out:
        out.write(f'Foreground idle CPU observation: {last_ticks - first_ticks} CPU ticks / 2 s\n')

    # A reversible display override triggers genuine window/configuration changes.
    physical_width, physical_height = map(int, re.findall(r'(\d+)x(\d+)', original_size)[-1])
    smaller = str(physical_width * 3 // 4 // 2 * 2) + 'x' + str(physical_height * 3 // 4 // 2 * 2)
    before_resize = native_logs()
    resize_applied = True  # Set before issuing the command, for restoration on any failure.
    run('shell', 'wm', 'size', smaller)
    wait_for(lambda output: dimensions(output) and dimensions(output)[-1] != initial_dimensions,
             'render surface dimensions changed after wm size')
    wait_count('Native window resized:', before_resize.count('Native window resized:') + 1)
    require(pid() == process_id, 'display resize retains process')
    time.sleep(1)
    screenshot('triangle-resized.png')
    run('shell', 'wm', 'size', restore_size)
    resize_applied = False
    wait_for(lambda output: dimensions(output) and dimensions(output)[-1] == initial_dimensions,
             'render surface dimensions restored')
    time.sleep(1)
    screenshot('triangle-restored.png')

    # Exercise framework destruction and new ownership, instead of relying on kill.
    before_clear = native_logs()
    launch('-f', '0x10008000')
    wait_count('Native application destroyed', before_clear.count('Native application destroyed') + 1)
    wait_count('Native application started', before_clear.count('Native application started') + 1)
    wait_count('Frame presented:', before_clear.count('Frame presented:') + 1)
    require(pid() == process_id, 'task recreation retains process and renders again')

    # Back may finish or background a launcher root, depending on Android policy.
    before_back = native_logs()
    run('shell', 'input', 'keyevent', 'KEYCODE_BACK')
    wait_count('Native application paused', before_back.count('Native application paused') + 1)
    wait_count('Graphics suspended:', before_back.count('Graphics suspended:') + 1)
    launch()
    wait_count('Frame presented:', before_back.count('Frame presented:') + 1)
    time.sleep(1)
    screenshot('triangle-final.png')

    logs = native_logs()
    require('Native window destroyed' in logs and logs.count('Native window created:') >= 2,
            'Android native window destruction and recreation observed')
    require('GL resources released with current context' in logs and 'EGL resources released:' in logs,
            'explicit GL and EGL teardown observed')
    require(not re.search(r'\bE Ovirix\b|EGL error:|OpenGL error:|; FAIL', logs),
            'no Ovirix EGL/OpenGL errors in tested scenarios')
    # Reject any successful presentation between pause and the next resume.
    paused = False
    for line in logs.splitlines():
        if 'Native application paused' in line:
            paused = True
        if 'Native application resumed' in line:
            paused = False
        require_no_frame = paused and 'Frame presented:' in line
        if require_no_frame:
            raise RuntimeError('Presentation while application was paused: ' + line)
    require(True, 'all recorded frames occurred while resumed')
    crash = run('logcat', '-b', 'crash', '-d', '-v', 'threadtime', '-T', start_time, '--pid=' + process_id)
    (evidence / 'crash-logcat.log').write_text(crash or '(no crash entries)\n')
    process_logs = run('logcat', '-b', 'main,system,crash', '-d', '-v', 'threadtime',
                       '-T', start_time, '--pid=' + process_id, record=False)
    (evidence / 'process-logcat.log').write_text(process_logs)
    require(not re.search(r'Fatal signal|FATAL EXCEPTION|Abort message|backtrace:', crash),
            'no fatal exception or native crash')
    exits = run('shell', 'dumpsys', 'activity', 'exit-info', package)
    require(not re.search(r'reason=\d+ \((?:CRASH|CRASH_NATIVE|ANR)\)', exits), 'no crash or ANR in exit history')
    require(pid() == process_id, 'final process still active')
    installed_path = run('shell', 'pm', 'path', package).strip().removeprefix('package:')
    digest = hashlib.sha256(apk.read_bytes()).hexdigest()
    require(run('shell', 'sha256sum', installed_path).split()[0] == digest, 'installed APK matches inspected APK')
    labels = ('EGL version:', 'GL_VENDOR:', 'GL_RENDERER:', 'GL_VERSION:',
              'GL_SHADING_LANGUAGE_VERSION:', 'GL_MAX_TEXTURE_SIZE:', 'GL_MAX_VERTEX_ATTRIBS:',
              'OpenGL ES context active:', 'Render surface dimensions:')
    capabilities = list(dict.fromkeys(line.split('Ovirix', 1)[-1].strip(' :')
                    for line in logs.splitlines() if any(label in line for label in labels)))
    (evidence / 'gpu-capabilities.txt').write_text('\n'.join(capabilities) + '\n')
    print('Phase 2 device scenarios completed. Display restored; triangle left visible.', flush=True)
finally:
    if resize_applied:
        run('shell', 'wm', 'size', restore_size)
    save_logs()
