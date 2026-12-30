#!/usr/bin/env python3
"""Summarize observed presentation intervals inside recorded exploration windows.

SurfaceFlinger actualPresentTime is the duration clock. Host receipt timestamps
only locate records approximately inside the Logcat active windows; two seconds
are excluded at each boundary. This is an observed presentation distribution,
not a measurement of CPU frame durations or proof of complete trace coverage.
"""
import argparse
from datetime import datetime
import json
from pathlib import Path
import re
import statistics
from collections import Counter

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('label')
p.add_argument('--walk', action='append', required=True)
a = p.parse_args()
if not all(re.fullmatch('[A-Za-z0-9-]+', s) for s in [a.label, *a.walk]):
    p.error('Invalid evidence label')
folder = Path(__file__).resolve().parents[1] / 'docs/reports/evidence/phase-06'
metadata = json.loads((folder/(a.label+'-surface-metadata.json')).read_text())
clock = json.loads((folder / metadata.get('clock_check','presentation-clock-check.json')).read_text())
device_epoch, device_zone = clock['device_epoch_and_utc_offset'].split(',')
if device_zone != clock['host_utc_offset']:
    raise ValueError('Logcat and host time zones differ; explicit conversion required')
# `date +%s` is truncated to one second; retain that uncertainty instead of
# treating a coarse epoch sample as an exact cross-device synchronization.
offset_low = int(device_epoch) - clock['host_epoch_after']
offset_high = int(device_epoch) + 1 - clock['host_epoch_before']
phone_wall_offset = (offset_low + offset_high) / 2
device_wall_anchor = int(device_epoch)
log_year = datetime.fromtimestamp(device_wall_anchor).year

def stamp(line):
    # Preserve the collection's year when reanalyzing archived evidence; also
    # handle a route that straddles New Year without assigning a negative span.
    candidates = []
    for year in (log_year-1, log_year, log_year+1):
        try:
            candidates.append(datetime.strptime(str(year) + '-' + line[:18],
                                               '%Y-%m-%d %H:%M:%S.%f').timestamp())
        except ValueError:
            continue  # February29 has no candidate in an adjacent common year.
    if not candidates:
        raise ValueError('Invalid Logcat timestamp: ' + line[:18])
    return min(candidates, key=lambda value: abs(value-device_wall_anchor)) - phone_wall_offset

def windows(label):
    begin = None
    segments = []
    complete = False
    for line in (folder / (label + '-live.log')).read_text().splitlines():
        if 'QUALIFICATION exploration begin;' in line:
            begin = stamp(line)
        elif 'QUALIFICATION checkpoint pause begin;' in line and begin is not None:
            segments.append((begin, stamp(line)))
            begin = None
        elif 'QUALIFICATION checkpoint pause end;' in line:
            begin = stamp(line)
        elif 'QUALIFICATION exploration end;' in line:
            if begin is not None:
                segments.append((begin, stamp(line)))
                begin = None
            complete = True
    if not complete:
        raise ValueError('Exploration is incomplete: ' + label)
    return [(lo + 2, hi - 2) for lo, hi in segments if hi - lo > 4]

def percent(values, fraction):
    return sorted(values)[min(len(values)-1, int((len(values)-1)*fraction))]

intervals = {label: windows(label) for label in a.walk}
previous = {}
seen = set()
observations = {label: [] for label in a.walk}
coverage = {label: [] for label in a.walk}
presentations = {label: {} for label in a.walk}
batch_last_receipt = {}
collector_gaps = []
records = {}
max_received_stamp = {}
late_records = 0
with (folder / (a.label + '-surface-frames.jsonl')).open() as source:
    for line in source:
        row = json.loads(line)
        layer = row['layer']
        actual = row['actual_present_ns']
        key = (layer, actual)
        if key in seen:
            continue
        seen.add(key)
        if actual < max_received_stamp.get(layer, 0):
            late_records += 1
        max_received_stamp[layer] = max(actual, max_received_stamp.get(layer, 0))
        records[key] = row
        receipt = row['receipt_epoch_ns']
        old_receipt = batch_last_receipt.get(layer)
        if old_receipt is not None and receipt != old_receipt and receipt-old_receipt > 2_500_000_000:
            collector_gaps.append({'layer': layer, 'host_receipt_gap_seconds': (receipt-old_receipt)/1e9})
        batch_last_receipt[layer] = receipt

# Fences can become available in a later snapshot. Arrival order is not
# presentation order; sort before deriving intervals instead of dropping them.
for (layer, actual), row in sorted(records.items()):
        receipt = row['receipt_epoch_ns']
        # One receipt anchor per ring snapshot; retain real timestamp intervals.
        wall = (receipt - row['batch_last_present_ns'] + actual) / 1e9
        old = previous.get(layer)
        for label, segments in intervals.items():
            for lo, hi in segments:
                if lo <= wall <= hi:
                    coverage[label].append(wall)
                    presentations[label].setdefault((layer, lo, hi), []).append(actual)
                    if old is not None and lo <= old[1] <= hi and actual > old[0]:
                        observations[label].append((actual-old[0])/1e6)
                    break
        previous[layer] = (actual, wall)

result = {
    'source': 'SurfaceFlinger actualPresentTime, second latency column',
    'clock_for_intervals': 'device monotonic nanoseconds',
    'scope': 'observed presentations in completed active exploration windows',
    'boundary_margin_seconds': 2,
    'phone_minus_host_wall_offset_seconds_estimate': phone_wall_offset,
    'phone_minus_host_wall_offset_seconds_bounds': [offset_low, offset_high],
    'wall_anchor_uncertainty': 'host receipt minus last ring presentation; transport/display latency not calibrated',
    'coverage_claim': 'Observed frames only. A timestamp ring is not an exhaustive GPU/CPU trace.',
    'collector_receipt_gaps_over_2_5_seconds': collector_gaps,
    'late_records_recovered_below_previous_maximum': late_records,
    'collector_version': metadata.get('collector_version', 1),
    'legacy_sampling_limitation': ('Legacy sampling can lose timestamps between snapshots; do not attribute inter-batch gaps to game stalls.'
                                   if metadata.get('collector_version', 1) < 3 else None),
    'apk_sha256': metadata['apk_sha256'],
    'walks': {},
}
for label, values in observations.items():
    if not values:
        raise ValueError('No matching presentation intervals: ' + label)
    result['walks'][label] = {
        'observed_intervals': len(values),
        'observed_interval_seconds': sum(values)/1000,
        'mean_ms': statistics.mean(values),
        'p50_ms': statistics.median(values),
        'p95_ms': percent(values, .95),
        'p99_ms': percent(values, .99),
        'max_ms': max(values),
        'intervals_over_33_333_ms': sum(v > 33.333334 for v in values),
        'first_approximate_wall_epoch': min(coverage[label]),
        'last_approximate_wall_epoch': max(coverage[label]),
        'requested_window_seconds_after_margin': sum(hi-lo for lo,hi in intervals[label]),
    }
    fps_windows = []
    for stamps in presentations[label].values():
        full_seconds = int((stamps[-1]-stamps[0])/1e9)
        bins = Counter((stamp-stamps[0])//1_000_000_000 for stamp in stamps)
        fps_windows.extend(bins.get(i, 0) for i in range(full_seconds))
    result['walks'][label]['presentation_full_second_windows'] = len(fps_windows)
    result['walks'][label]['presentation_min_count_per_full_second'] = min(fps_windows) if fps_windows else None
    result['walks'][label]['presentation_mean_count_per_full_second'] = statistics.mean(fps_windows) if fps_windows else None

if metadata.get('raw_snapshots'):
    previous_snapshots = {}
    snapshot_counts = {label: {'snapshots': 0, 'minimum_overlap': None, 'non_overlapping_pairs': 0} for label in a.walk}
    for line in (folder/metadata['raw_snapshots']).open():
        batch = json.loads(line)
        wall = batch['receipt_epoch_ns']/1e9
        valid = {row[1] for row in batch['rows'] if 0 < row[1] < 9223372036854775807}
        if not valid:
            continue
        for label, segments in intervals.items():
            for index, (lo, hi) in enumerate(segments):
                if not lo <= wall <= hi:
                    continue
                key = (label, index, batch['layer'])
                item = snapshot_counts[label]
                item['snapshots'] += 1
                old = previous_snapshots.get(key)
                if old is not None:
                    overlap = len(old & valid)
                    item['minimum_overlap'] = overlap if item['minimum_overlap'] is None else min(overlap, item['minimum_overlap'])
                    item['non_overlapping_pairs'] += overlap == 0
                previous_snapshots[key] = valid
    for label, item in snapshot_counts.items():
        result['walks'][label]['raw_snapshot_continuity'] = item
output = folder / (a.label+'-analysis.json')
output.write_text(json.dumps(result, indent=2)+'\n')
print(json.dumps(result, indent=2))
