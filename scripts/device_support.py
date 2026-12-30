"""Small ADB helpers shared by the independent device qualification scripts."""
from pathlib import Path
import hashlib
import re
import shlex
import struct
import subprocess
import time

ROOT=Path(__file__).resolve().parents[1]
PACKAGE='com.gaspardkirira.ovirix'
COMPONENT=PACKAGE+'/android.app.NativeActivity'

class Device:
    def __init__(self,phase,adb,serial,transcript_name='device-tests.log'):
        self.base=[adb,'-s',serial]
        self.evidence=ROOT/f'docs/reports/evidence/phase-{phase:02d}'
        self.evidence.mkdir(parents=True,exist_ok=True)
        self.transcript=self.evidence/transcript_name
        self.transcript.write_text(f'Phase {phase} device qualification\n')
        self.start_time=None
        self.pid=None
        self.uid=None

    def target_uid(self):
        if self.uid is None:
            text=self.run('shell','cmd','package','list','packages','-U',PACKAGE)
            match=re.search(r'uid:(\d+)',text)
            if not match or int(match.group(1))<10000:raise RuntimeError('Cannot determine Ovirix application UID')
            self.uid=int(match.group(1))
        return self.uid

    def foreground(self):
        text=self.run('shell','dumpsys','activity','activities',record=False)
        return any('topResumedActivity=' in line and COMPONENT in line for line in text.splitlines())

    def require_foreground(self):
        self.check(self.foreground(),'Ovirix foreground required before touch injection')

    def require_available_test_window(self):
        # A new case must not take the phone away from an unrelated app.
        # Force-stopping our previous case legitimately returns to Home.
        for _ in range(3):
            activities=self.run('shell','dumpsys','activity','activities',record=False)
            top='\n'.join(line for line in activities.splitlines() if 'topResumedActivity=' in line)
            home=self.run('shell','cmd','package','resolve-activity','--brief','-a',
                          'android.intent.action.MAIN','-c','android.intent.category.HOME',record=False)
            home_components=[line.strip() for line in home.splitlines() if '/' in line and ' ' not in line.strip()]
            launcher=home_components[-1].split('/',1)[0]+'/' if home_components else None
            if COMPONENT in top or (launcher and launcher in top):
                self.check(True,'Prelaunch window is Ovirix or the idle launcher')
                return
            time.sleep(2)
        raise RuntimeError('Phone unavailable for a new Ovirix case; no launch or external gestures sent')

    def run(self,*parts,record=True,timeout=60):
        forwarded=['shell',shlex.join(parts[1:])] if parts[0]=='shell' else list(parts)
        command=self.base+forwarded
        r=subprocess.run(command,text=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=timeout)
        if record:
            with self.transcript.open('a') as f:f.write('\n$ '+shlex.join(command)+'\n'+r.stdout+f'\n[exit={r.returncode}]\n')
        r.check_returncode()
        return r.stdout

    def check(self,condition,description):
        if not condition:raise RuntimeError(description)
        with self.transcript.open('a') as f:f.write('PASS: '+description+'\n')
        print('PASS:',description,flush=True)

    def logs(self):
        return self.run('logcat','-b','main','-d','-v','threadtime','-T',self.start_time,'Ovirix:V','*:S',record=False)

    def wait(self,message,count=1):
        for _ in range(80):
            text=self.logs()
            if text.count(message)>=count:return text
            time.sleep(.2)
        raise RuntimeError('Missing log: '+message)

    def launch(self,*flags):
        self.require_available_test_window()
        result=self.run('shell','am','start','-W',*flags,'-n',COMPONENT)
        self.check('Status: ok' in result and 'Error:' not in result,'am start successful')

    def install(self,*launch_flags):
        self.check(self.run('get-state').strip()=='device','ADB authorized')
        self.check(self.run('shell','getprop','ro.product.model').strip()=='Pixel 6 Pro','Pixel 6 Pro selected')
        self.require_available_test_window()
        self.run('shell','input','keyevent','KEYCODE_WAKEUP')
        # Do not dismiss a lock screen. The owner configured Stay Awake;
        # a secure lock must be resolved by the owner, never bypassed here.
        self.check('Success' in self.run('install','-r',str(ROOT/'app/build/outputs/apk/debug/app-debug.apk')),'APK installed')
        time.sleep(2)
        self.run('shell','am','force-stop',PACKAGE)
        self.start_time=self.run('shell','date','+%m-%d %H:%M:%S.000').strip()
        self.launch(*launch_flags)
        self.wait('Frame presented:')
        self.pid=self.run('shell','pidof',PACKAGE).strip()
        self.check(self.pid.isdigit(),'native process active: '+self.pid)
        self.check('C++20 proof: __cplusplus=202002;' in self.logs() and '; PASS' in self.logs(),'C++20 retained')

    def capture(self,name):
        cmd=self.base+['exec-out','screencap','-p']
        for attempt in range(3):
            result=subprocess.run(cmd,capture_output=True,timeout=15)
            png=result.stdout.startswith(b'\x89PNG\r\n\x1a\n') and len(result.stdout)>=24
            width,height=struct.unpack('>II',result.stdout[16:24]) if png else (0,0)
            with self.transcript.open('a') as f:
                f.write('$ '+shlex.join(cmd)+' > '+str(self.evidence/name)+
                        f' [attempt={attempt+1}; exit={result.returncode}; dimensions={width}x{height}]\n'+
                        result.stderr.decode(errors='replace')+'\n')
            # Home can rotate the display before the landscape app returns;
            # wait for the final display orientation, not an animation frame.
            if result.returncode==0 and png and width>height:
                (self.evidence/name).write_bytes(result.stdout)
                self.check(True,'PNG captured: '+name)
                return
            time.sleep(.5)
        raise RuntimeError('ADB screencap failed after three attempts: '+name)

    def lifecycle(self,cycles=3):
        # Logcat is a ring buffer. Counts of all retained messages can decrease
        # during a long run; compare the latest matching record instead.
        def latest(message):
            return next((line for line in reversed(self.logs().splitlines())
                         if message in line and re.search(r'\s'+self.pid+r'\s',line)),None)
        def wait_new(message,previous):
            for _ in range(80):
                current=latest(message)
                if current is not None and current!=previous:return
                time.sleep(.2)
            raise RuntimeError('Missing fresh lifecycle log: '+message)
        for i in range(cycles):
            self.require_foreground()
            pause=latest('Native application paused')
            self.run('shell','input','keyevent','KEYCODE_HOME');wait_new('Native application paused',pause)
            time.sleep(.8);frame=latest('Frame presented:');time.sleep(.6)
            self.check(latest('Frame presented:')==frame,f'cycle {i+1}: no suspended frames')
            self.launch();wait_new('Frame presented:',frame)
            self.check(self.run('shell','pidof',PACKAGE).strip()==self.pid,f'cycle {i+1}: process retained')

    def finish(self):
        logs=self.logs();(self.evidence/'native-logcat.log').write_text(logs)
        self.check(not re.search(r'\bE Ovirix\b|EGL error:|OpenGL error:|; FAIL',logs),'no application or graphics errors')
        crash=self.run('logcat','-b','crash','-d','-v','threadtime','-T',self.start_time,'--pid='+self.pid)
        (self.evidence/'crash-logcat.log').write_text(crash or '(no entries)\n')
        self.check(not re.search(r'Fatal signal|FATAL EXCEPTION|backtrace:|Abort message',crash),'no native/fatal crash')
        exits=self.run('shell','dumpsys','activity','exit-info',PACKAGE)
        self.check(not re.search(r'reason=\d+ \((?:CRASH|CRASH_NATIVE|ANR)\)',exits),'no crash/ANR in exit history')
        self.check(self.run('shell','pidof',PACKAGE).strip()==self.pid,'final process active')
        path=self.run('shell','pm','path',PACKAGE).strip().removeprefix('package:')
        sha=hashlib.sha256((ROOT/'app/build/outputs/apk/debug/app-debug.apk').read_bytes()).hexdigest()
        self.check(self.run('shell','sha256sum',path).split()[0]==sha,'installed APK identity matches')
