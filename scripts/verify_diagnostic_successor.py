#!/usr/bin/env python3
"""Verify the phase-6 diagnostic-only 40Hz -> 32Hz package correction.

This requires identical compiled runtime sections and relocations before
linking, except the exact diagnostic text. Linker string-pool reordering can
change final addresses and linked instructions; those packages are not called
byte-identical. Original measured APKs and reports retain their own identities.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import zipfile

from device_support import ROOT

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--before-apk', type=Path, required=True)
p.add_argument('--after-apk', type=Path, required=True)
p.add_argument('--before-source', type=Path, required=True)
p.add_argument('--manifest', type=Path, required=True)
p.add_argument('--before-object', type=Path, required=True)
p.add_argument('--after-object', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
old_text = b'presentation target=40Hz'
new_text = b'presentation target=32Hz'
renderer = 'app/src/main/cpp/voxel_renderer.cpp'
sha = lambda data: hashlib.sha256(data).hexdigest()
before_source = a.before_source.read_bytes()
assert before_source.count(old_text) == 1
assert before_source.replace(old_text, new_text) == (ROOT / renderer).read_bytes()
manifest = json.loads(a.manifest.read_text())
assert sha(a.before_apk.read_bytes()) == manifest['apk_sha256']
for name, expected in manifest['application_build_sources_sha256'].items():
    actual = before_source if name == renderer else (ROOT / name).read_bytes()
    assert sha(actual) == expected, 'Other application source changed: ' + name

def sections(data, include_relocations=False):
    assert data[:6] == b'\x7fELF\x02\x01'
    assert struct.unpack_from('<H', data, 18)[0] == 183  # AArch64
    offset = struct.unpack_from('<Q', data, 40)[0]
    stride, count, names_index = struct.unpack_from('<HHH', data, 58)
    headers = [struct.unpack_from('<IIQQQQIIQQ', data, offset + i * stride)
               for i in range(count)]
    names = headers[names_index]
    table = data[names[4]:names[4] + names[5]]
    result = {}
    for header in headers:
        name = table[header[0]:].split(b'\0', 1)[0].decode()
        if not header[2] & 2 and not (
                include_relocations and name.startswith('.rela.')
                and not name.startswith('.rela.debug')):
            continue
        payload = b'' if header[1] == 8 else data[header[4]:header[4] + header[5]]
        result[name] = (header, payload)
    return result

def symbols(data):
    offset = struct.unpack_from('<Q', data, 40)[0]
    stride, count, _ = struct.unpack_from('<HHH', data, 58)
    headers = [struct.unpack_from('<IIQQQQIIQQ', data, offset + i * stride)
               for i in range(count)]
    symtab = next(h for h in headers if h[1] == 2)
    strings = headers[symtab[6]]
    table = data[strings[4]:strings[4] + strings[5]]
    result = []
    for index in range(symtab[5] // symtab[9]):
        name, info, other, section, value, size = struct.unpack_from(
            '<IBBHQQ', data, symtab[4] + index * symtab[9])
        if info & 15 == 4:  # STT_FILE changes with the temporary input filename.
            continue
        result.append((index, table[name:].split(b'\0', 1)[0].decode(),
                       info, other, section, value, size))
    return result

before_object, after_object = a.before_object.read_bytes(), a.after_object.read_bytes()
before, after = sections(before_object, True), sections(after_object, True)
assert before.keys() == after.keys()
assert symbols(before_object) == symbols(after_object), 'Symbol/relocation targets changed'
checked, differences = {}, {}
for name, (header, payload) in before.items():
    other_header, other = after[name]
    # File offsets may move when debug paths differ; runtime layout may not.
    assert header[1:4] + header[5:] == other_header[1:4] + other_header[5:], name
    if payload != other:
        differences[name] = {'before_sha256': sha(payload), 'after_sha256': sha(other)}
        assert name == '.rodata.str1.1', 'Other compiled runtime bytes changed: ' + name
        assert payload.count(old_text) == 1
        assert payload.replace(old_text, new_text) == other
    checked[name] = {'bytes': len(payload), 'identical': payload == other,
                     'before_sha256': sha(payload), 'after_sha256': sha(other)}
assert set(differences) == {'.rodata.str1.1'}
assert any(n.startswith('.text') for n in checked)

with zipfile.ZipFile(a.before_apk) as old_zip, zipfile.ZipFile(a.after_apk) as new_zip:
    assert set(old_zip.namelist()) == set(new_zip.namelist())
    native = 'lib/arm64-v8a/libovirix.so'
    changed_entries = []
    for name in old_zip.namelist():
        if old_zip.read(name) != new_zip.read(name):
            assert name == native or name.startswith('META-INF/'), name
            changed_entries.append(name)
    old_linked, new_linked = sections(old_zip.read(native)), sections(new_zip.read(native))
    assert old_linked.keys() == new_linked.keys()
    linked_differences = []
    for name, (header, payload) in old_linked.items():
        other_header, other = new_linked[name]
        assert header == other_header, 'Linked runtime section layout changed: ' + name
        if payload != other:
            linked_differences.append(name)
    result = {'status': 'PASS', 'scope': 'Diagnostic text only; original measurements retain their original APK SHA',
              'before_apk_sha256': sha(a.before_apk.read_bytes()),
              'after_apk_sha256': sha(a.after_apk.read_bytes()),
              'source_change': 'Exact single replacement: presentation target=40Hz -> presentation target=32Hz',
              'all_other_application_build_sources_identical': True,
              'all_compiled_runtime_instructions_identical_before_link': True,
              'compiled_relocations_and_symbol_targets_identical': True,
              'before_object_sha256': sha(before_object),
              'after_object_sha256': sha(after_object),
              'compiled_runtime_sections': checked, 'changed_zip_entries': changed_entries,
              'linked_sections_with_changed_bytes': linked_differences,
              'linked_byte_identity_claimed': False,
              'linker_note': 'String-pool reordering changes final string addresses and their linked references; source, unlinked instructions, runtime data except the exact diagnostic text, and relocation targets are verified instead.',
              'new_package_device_checks': 'NOT TESTED by this comparison; separate installation qualification required'}
a.output.write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps({k: v for k, v in result.items() if k != 'compiled_runtime_sections'}, indent=2))
