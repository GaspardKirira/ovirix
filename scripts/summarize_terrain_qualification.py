#!/usr/bin/env python3
"""Build an evidence manifest only after all required phase-6 checks succeed."""
import argparse
import hashlib
import json
import re
from pathlib import Path
from device_support import ROOT
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--handoff',required=True);p.add_argument('--gallery',required=True)
p.add_argument('--walk-label',action='append',help='Completed walk evidence label; repeat for each qualified route')
p.add_argument('--review',default='visual-review.json')
p.add_argument('--presentation',default='lod-final-metrics-03')
p.add_argument('--cpu-prefix',default='volume-final',help='Current matching host/release/sanitizers evidence prefix')
p.add_argument('--apk',type=Path,default=ROOT/'app/build/outputs/apk/debug/app-debug.apk',help='Measured APK, including an archived package when reproducing an earlier report')
p.add_argument('--candidate',default='candidate.json',help='Candidate metadata basename in the phase-6 evidence directory')
a=p.parse_args()
if not all(re.fullmatch('[A-Za-z0-9-]+',x) for x in (a.handoff,a.gallery,a.presentation,a.cpu_prefix)):p.error('Invalid labels')
if not re.fullmatch('[A-Za-z0-9-]+\.json',a.review):p.error('Review must be an evidence JSON basename')
if not re.fullmatch('[A-Za-z0-9-]+\.json',a.candidate):p.error('Candidate must be an evidence JSON basename')
if a.walk_label and not all(re.fullmatch('[A-Za-z0-9-]+',x) for x in a.walk_label):p.error('Invalid walk labels')
e=ROOT/'docs/reports/evidence/phase-06'
read=lambda name:json.loads((e/name).read_text())
candidate=read(a.candidate);handoff=read(a.handoff+'.json');gallery=read(a.gallery+'.json');review=read(a.review)
sha=hashlib.sha256(a.apk.read_bytes()).hexdigest()
assert sha==candidate['sha256']==handoff['apk_sha256']==gallery['apk_sha256']==review['apk_sha256']
assert handoff['stage']=='technical checks passed; owner visual review pending'
assert handoff['airplane_restored'] and not handoff['airplane_restore_required'] and handoff['normal_destruction_completed']
assert handoff['owner_preferences_preserved']
assert {s['name'] for s in gallery['scenes']}=={'plain','cliff','summit','snow','ice','beach','canyon','cave','highland'}
assert gallery['all_settled_views_at_least_30_fps'],'A settled visual qualification view missed the frame rate target'
pictures={x for s in gallery['scenes'] for x in s['pictures']}
assert pictures=={x['picture'] for x in review['images']},'Every actual gallery image must be inspected'
assert all(x['technical_visual_check']=='passed' for x in review['images'])
assert all((e/x).is_file() for x in pictures)
gallery_statuses=[]
for scene in gallery['scenes']:
    samples=sorted(e.glob(a.gallery+'-'+scene['name']+'-thermal-*.log'))
    assert samples,'Every completed gallery scene needs thermal observations'
    for sample in samples:
        status=re.search(r'Thermal Status:\s*(\d+)',sample.read_text())
        assert status,'Gallery thermal state must be readable'
        gallery_statuses.append(int(status[1]))
assert max(gallery_statuses)<=2,'Final gallery must remain below severe thermal status'
labels=(a.walk_label or ['descent-final-04','explore-424242-01','explore-20261229-01','explore-random-01','explore-random-03'])+[a.handoff+'-offline']
results=[];memory=[];thermal={};statuses=[];fps_total=0;fps_windows=0
for label in labels:
    d=read(label+'-analysis.json');assert d['complete'] and d['observed_budget_checks_passed'] and d['all_windows_at_least_30']
    assert d['sampled_horizontal_metres']>10,'Inputs alone are not exploration'
    if label!=a.handoff+'-offline':
        metadata=read(label+'.json');assert metadata['apk_sha256']==sha
        for i,s in enumerate(metadata['memory_thermal_samples']):
            if s['thermal_status'] is not None:statuses.append(s['thermal_status'])
            if s['pss_kib'] and s['elapsed_s']>60 and s['elapsed_s']<60+d['active_input_seconds']:memory.append(s['pss_kib'])
            text=(e/f'{label}-thermal-{i:03d}.log').read_text().split('Current temperatures from HAL:',1)[1].split('Current cooling devices',1)[0]
            for val,name in re.findall(r'Temperature\{mValue=([\d.]+), mType=[^,]+, mName=([^,]+)',text):thermal.setdefault(name,[]).append(float(val))
    results.append(dict(label=label,**d));fps_total+=d['fps_mean']*d['fps_windows'];fps_windows+=d['fps_windows']
duration=sum(x['active_input_seconds'] for x in results);assert duration>=1800,'At least30 real active minutes on final APK required'
assert len({x['seed'] for x in results})>=5,'Three representative and two random seeds required'
for name in (a.cpu_prefix+'-host.log',a.cpu_prefix+'-sanitizers.log',a.cpu_prefix+'-release.log'):
    assert '100% tests passed, 0 tests failed' in (e/name).read_text()
for name in ('android-final-core_tests.log','android-final-terrain_tests.log'):
    assert 'PASS phase' in (e/name).read_text()
assert read('cross-platform-final.json')['all_reference_fingerprints_match']
assert read('checklist-requirements-audit.json')['every_original_requirement_retained_verbatim']
statuses += gallery_statuses+[item['status'] for item in handoff['thermal_checkpoints']]
assert statuses and max(statuses)<=2,'Completed qualification cases must remain below severe thermal status'
presentation=read(a.presentation+'-analysis.json')
assert presentation['apk_sha256']==sha and presentation['collector_version']>=3
assert presentation['walks']
for item in presentation['walks'].values():
    assert item['observed_interval_seconds']>=200
    assert item['presentation_min_count_per_full_second']>=30
    assert item['raw_snapshot_continuity']['non_overlapping_pairs']==0
    assert item['raw_snapshot_continuity']['minimum_overlap']>0
candidate['device_validation']='technical qualification passed; owner review pending'
(e/a.candidate).write_text(json.dumps(candidate,indent=2)+'\n')
result={'status':'technical qualification passed; owner artistic/touch review pending','apk':candidate,'walks':results,'active_seconds_final_apk':duration,'sampled_horizontal_metres_final_apk':sum(x['sampled_horizontal_metres'] for x in results),'fps_windows':fps_windows,'fps_mean_by_window':fps_total/fps_windows,'fps_min_window':min(x['fps_min'] for x in results),'windows_below_30':sum(x['windows_below_30'] for x in results),'warm_active_pss_kib_range':[min(memory),max(memory)],'current_hal_temperature_ranges':{k:[min(v),max(v)] for k,v in thermal.items() if k in ('battery','VIRTUAL-SKIN','G3D')},'reviewed_gallery_images':len(pictures),'owner_manual_review':'NOT TESTED','involuntary_context_loss':'NOT REPRODUCED','device':'Pixel6Pro API37, pages4KiB','render_3d':[1920,886],'native_surface_and_controls':[3120,1440],'presentation_target_hz':candidate.get('presentation_target_hz',40),'physics_hz':120,'render_distance_tested':2}
result['android_thermal_states_observed']=sorted(set(statuses))
result['thermal_scope']='Completed final walks, gallery and handoff. Earlier candidates reached3 and required documented cooldowns; no absence-of-heating claim.'
result['presentation_evidence']=a.presentation+'-analysis.json'
result['observed_presentation_statistics']=presentation['walks']
(e/'qualification-summary.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps({k:v for k,v in result.items() if k!='walks'},indent=2))
