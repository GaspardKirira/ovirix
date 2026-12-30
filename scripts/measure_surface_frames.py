#!/usr/bin/env python3
"""Read actual Ovirix presentation timestamps without enabling global tracing.

Records CLOCK_MONOTONIC timestamps from SurfaceFlinger's latency ring. The
receipt epoch is an approximate anchor only; intervals use device timestamps.
No other application layer is retained and no phone setting is modified.
"""
import argparse,json,re,shlex,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--adb',required=True);p.add_argument('--serial',required=True);p.add_argument('--label',required=True);p.add_argument('--seconds',type=int,default=2400);p.add_argument('--interval',type=float,default=.25);a=p.parse_args()
if not re.fullmatch('[A-Za-z0-9-]+',a.label):p.error('Invalid label')
if not .2<=a.interval<=1:p.error('Interval must be between 0.2 and 1 second')
root=Path(__file__).resolve().parents[1];folder=root/'docs/reports/evidence/phase-06';path=folder/(a.label+'-surface-frames.jsonl')
if path.exists():p.error('Evidence already exists')
base=[a.adb,'-s',a.serial];layer=None;seen=set();started=time.monotonic();next_status=started;count=0;failures=0
clock={'host_epoch_before':time.time(),'host_utc_offset':time.strftime('%z')}
clock['device_epoch_and_utc_offset']=subprocess.check_output(base+['shell','date','+%s,%z'],text=True,timeout=12).strip()
clock['host_epoch_after']=time.time()
clock_name=a.label+'-clock-check.json';(folder/clock_name).write_text(json.dumps(clock,indent=2)+'\n')
metadata={'collector_version':4,'clock_check':clock_name,'poll_interval_seconds':a.interval,'source':'SurfaceFlinger --latency; second column actualPresentTime','clock':'device monotonic nanoseconds','receipt_epoch':'host approximate, not used for frame durations','apk_sha256':__import__('hashlib').sha256((root/'app/build/outputs/apk/debug/app-debug.apk').read_bytes()).hexdigest(),'settings_changed':False,'late_fence_records':'Retain unseen timestamps even below the previous maximum; sort per layer during analysis','raw_snapshots':a.label+'-surface-batches.jsonl'}
(folder/(a.label+'-surface-metadata.json')).write_text(json.dumps(metadata,indent=2)+'\n')
def shell(*args):return subprocess.check_output(base+['shell',shlex.join(args)],text=True,stderr=subprocess.STDOUT,timeout=12)
with path.open('w') as out, (folder/(a.label+'-surface-batches.jsonl')).open('w') as batches:
 while time.monotonic()-started<a.seconds:
  try:
   if layer is None:
    names=shell('dumpsys','SurfaceFlinger','--list').splitlines()
    names=[x.split('{',1)[1].rsplit('}',1)[0].split(' parentId',1)[0] for x in names if 'VRI-com.gaspardkirira.ovirix/android.app.NativeActivity#' in x]
    if names:layer=names[-1];seen.clear()
   if layer:
    text=shell('dumpsys','SurfaceFlinger','--latency',layer);receipt=time.time_ns();lines=text.splitlines();refresh=int(lines[0]) if lines and lines[0].isdigit() else None
    rows=[tuple(map(int,x.split())) for x in lines[1:] if re.fullmatch(r'\d+\s+\d+\s+\d+',x)]
    batches.write(json.dumps({'layer':layer,'receipt_epoch_ns':receipt,'refresh_period_ns':refresh,'rows':rows},separators=(',',':'))+'\n');batches.flush()
    actual=sorted({v[1] for v in rows if 0<v[1]<9223372036854775807})
    for stamp in actual:
     if stamp not in seen:out.write(json.dumps({'layer':layer,'actual_present_ns':stamp,'receipt_epoch_ns':receipt,'batch_last_present_ns':actual[-1],'refresh_period_ns':refresh},separators=(',',':'))+'\n');count+=1;seen.add(stamp)
    if actual:seen={stamp for stamp in seen if stamp>=actual[-1]-10_000_000_000}
    else:layer=None
    out.flush()
   failures=0
  except (subprocess.SubprocessError,OSError,ValueError) as error:
   failures+=1
   print('Read-only frame collection retry:',type(error).__name__,flush=True);layer=None
   if failures>=3:time.sleep(min(30,max(0,a.seconds-(time.monotonic()-started))));failures=0
  now=time.monotonic()
  if now>=next_status:print('Own surface frames:',count,'elapsed_s:',round(now-started),flush=True);next_status=now+30
  time.sleep(a.interval)
print('Completed read-only frame collection:',count,flush=True)
