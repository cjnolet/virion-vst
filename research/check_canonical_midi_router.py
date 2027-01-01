#!/usr/bin/env python3
"""Check actual TI2 queued MIDI router against original firmware execution."""
import argparse
import importlib.metadata
import json
import shutil
import subprocess
import sys
from pathlib import Path

from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('firmware', 'original-source', 'original-build', 'output'):
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--ubsan', action='store_true')
    cohort = parser.add_mutually_exclusive_group()
    cohort.add_argument('--note-on', action='store_true',
                        help='Check the original P53337 part Note On frontier and P5334E return')
    cohort.add_argument('--note-voice', action='store_true',
                        help='Check uncut P53337 through allocation and source initialization')
    cohort.add_argument('--note-release', action='store_true',
                        help='Check uncut P53548 release after the qualified Note On cases')
    cohort.add_argument('--release-service', action='store_true',
                        help='Continue the retained physical and work records through P53632')
    cohort.add_argument('--arp-input', action='store_true',
                        help='Check P516A4/P51768 and their original MIDI and voice continuations')
    cohort.add_argument('--arp-scheduled', action='store_true',
                        help='Check retained ARP input through scheduled P5632E/P560A6 note calls')
    parser.add_argument('--trace-return-scene', type=int,
                        help='Observe original Note On register return for one --note-voice case')
    args = parser.parse_args()
    if args.trace_return_scene is not None and (not args.note_voice or args.trace_return_scene not in range(56)):
        parser.error('--trace-return-scene needs --note-voice and a scene from 0 through 55')
    if args.output.exists():
        raise RuntimeError('Use a fresh receipt')
    root = Path(__file__).resolve().parents[1]
    voice_test = args.note_voice or args.note_release or args.release_service or args.arp_input or args.arp_scheduled
    note_test = args.note_on or voice_test
    stem = ('canonical_midi_note_voice_check' if voice_test else
            'canonical_midi_note_on_check' if args.note_on else 'canonical_midi_router_check')
    reference = f'comparison/reference/{stem}.cpp'
    frozen = [root / p for p in (
        'include/virion/ti2_canonical_midi_router.hpp',
        'include/virion/ti2_program_context.hpp',
        'include/virion/ti2_canonical_held_note.hpp',
        'include/virion/ti2_canonical_midi_output.hpp',
        'include/virion/ti2_note_owner.hpp',
        'include/virion/ti2_arpeggiator.hpp',
        'include/virion/ti2_canonical_registers.hpp',
        reference,
        'tests/ti2_canonical_midi_router_test.cpp',
        'research/check_canonical_midi_router.py')]
    if note_test:
        frozen.append(root / 'include/virion/ti2_canonical_midi_note_on.hpp')
    if voice_test:
        frozen += [root / 'research/check_canonical_source_voice_init.py',
                   root / 'include/virion/ti2_canonical_midi_note_registers.hpp',
                   root / 'include/virion/ti2_canonical_midi_voice_onset.hpp',
                   root / 'include/virion/ti2_canonical_midi_part_release.hpp',
                   root / 'include/virion/ti2_canonical_arpeggiator_keys.hpp',
                   root / 'include/virion/ti2_canonical_arpeggiator.hpp']
    if args.release_service:
        frozen.append(root / 'comparison/reference_diagnostics.py')
    before = {str(p.relative_to(root)): sha256(p) for p in frozen}
    scope = ('Actual P53337 part Note On and P5334E part continuation through authentic onset/ARP/release/effect dispatch or return'
             if args.note_on else 'Actual P52CAD, P5231D, P54FA5, P54F3C and P5605B routing; indirect handlers observed')
    if args.note_voice:
        scope = 'Actual uncut part MIDI Note On P53337 through original physical/work allocation and P564CB source initialization'
    if args.note_release:
        scope = 'Actual uncut P53548 and zero-velocity P53337 on admitted voices, mirrored routing, physical release and held-key continuation'
    if args.release_service:
        scope = 'Actual Note On and Off followed by retained physical and work release consumption P53632'
    if args.arp_input:
        scope = 'Actual uncut P516A4/P51768 ARP input, original part/Matrix note owners and retained ordinary MIDI controls'
    if args.arp_scheduled:
        scope = 'Actual P5632E/P560A6 retained ARP scheduling and intrinsic notes after verified P516A4 input'
    report = dict(scope=scope,
                  source_sha256=before, runs=[], ubsan=args.ubsan)
    try:
        with audio_workspace() as scratch:
            from extract_effect_presets import extract
            _, _, memory, origin = extract(args.firmware.read_bytes())
            if origin['firmware_sha256'] != '8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a':
                raise RuntimeError('Unknown firmware')
            report.update(origin)
            seed = scratch / 'seed'
            with seed.open('w') as stream:
                for area, name in ((0, 'EXTERNAL'), (0, 'P'), (1, 'X'), (2, 'Y')):
                    for address, value in memory[name].items():
                        stream.write(f'{area:x} {address:x} {value:x}\n')
            report['seed_sha256'] = sha256(seed)
            resources = []
            if voice_test:
                from check_canonical_source_voice_init import write_source_matrix_resources
                resources = write_source_matrix_resources(memory, scratch)
                report['resource_sha256'] = {p.name: sha256(p) for p in resources}
            cpu = args.original_source / 'source/cpu/dsp56300/source'
            libs = args.original_build / 'dsp'
            libraries = [libs / p for p in ('dsp56kEmu/libdsp56kEmu.a',
                                            'dsp56kBase/libdsp56kBase.a', 'asmjit/libasmjit.a')]
            report['libraries_sha256'] = {str(p.relative_to(args.original_build)): sha256(p) for p in libraries}
            report['dependency_install'] = json.loads(importlib.metadata
                .distribution('freqheads-dsp-lab').read_text('direct_url.json'))
            headers = root / 'include'
            source = root / reference
            if note_test:
                pin = 'a5805e7b7645f9d62a6ecd4030991bab52bf9edf'
                if report['dependency_install'].get('vcs_info', {}).get('commit_id') != pin:
                    raise RuntimeError('Use the pinned DSP Lab environment')
                provenance = args.original_build / 'provenance.json'
                backend = json.loads(provenance.read_text())
                if (not backend['source_stable'] or
                    backend['libraries_sha256'] != report['libraries_sha256'] or
                    backend['mode_probe']['stdout'] != 'PASS g_useJIT=false FORCE_INTERPRETER\n' or
                    not all(sha256(cpu / name) == expected
                            for name, expected in backend['source_sha256'].items())):
                    raise RuntimeError('Use the provenance-verified debugger-off interpreter build')
                report['reference_provenance_sha256'] = sha256(provenance)
                headers = scratch / 'include'
                shutil.copytree(root / 'include', headers)
                source = scratch / f'{stem}.cpp'
                shutil.copyfile(root / reference, source)
                report['compiled_headers_sha256'] = {
                    str(p.relative_to(headers)): sha256(p) for p in sorted(headers.rglob('*.hpp'))
                }
            flags = ['-std=c++17', '-Wall', '-Wextra', '-Werror', '-pedantic',
                     '-I' + str(headers), '-I' + str(get_include()),
                     '-isystem', '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
            flags += ['-O1', '-fsanitize=undefined', '-fno-sanitize-recover=all'] if args.ubsan else ['-O2']
            if note_test:
                flags += ['-DDSP56K_FORCE_INTERPRETER']
            original, native = scratch / 'original', scratch / 'native'
            commands = [
                ('original-build', ['c++', *flags, '-DDSP56300_DEBUGGER=0', '-DASMJIT_STATIC',
                                    '-isystem', cpu, '-isystem', cpu / 'asmjit/src',
                                    source,
                                    *libraries, '-lpthread', '-o', original]),
                ('original', [original, seed, *resources, *(
                    ['scheduled'] if args.arp_scheduled else ['arp'] if args.arp_input else
                    ['release-service'] if args.release_service else ['release'] if args.note_release else
                    [str(args.trace_return_scene)] if args.trace_return_scene is not None else [])])]
            if not note_test:
                commands += [
                ('native-build', ['c++', *flags, root / 'tests/ti2_canonical_midi_router_test.cpp',
                                  root / 'tests/allocation_probe.cpp', '-o', native]),
                ('native', [native])]
            for name, command in commands:
                result = subprocess.run(list(map(str, command)), capture_output=True, text=True, timeout=600)
                report['runs'].append(dict(name=name, command=list(map(str, command)),
                                           exit=result.returncode, stdout=result.stdout, stderr=result.stderr))
                print(name, result.returncode, result.stdout[-2000:], result.stderr[-2000:], flush=True)
                if result.returncode or result.stderr:
                    raise RuntimeError(name + ' failed')
                if name == 'original':
                    if result.stdout.count('MMU based DSP memory setup successful') != 1 or 'fallback' in result.stdout.lower() or 'set_m@' in result.stdout or 'Configured multiple' in result.stdout:
                        raise RuntimeError('Genuine MMU mapping required')
                    if args.release_service:
                        sys.path.insert(0, str(root / 'comparison'))
                        from reference_diagnostics import check_reference_log
                        original_log = scratch / 'reference.log'
                        original_log.write_text(result.stdout)
                        report['diagnostics'] = {**check_reference_log(original_log), 'mmu_mappings': 1}
            report['source_stable'] = before == {str(p.relative_to(root)): sha256(p) for p in frozen}
            if note_test:
                report['source_stable'] = (report['source_stable'] and sha256(source) == before[reference] and
                    all(sha256(headers / p) == fingerprint
                        for p, fingerprint in report['compiled_headers_sha256'].items()))
            if not report['source_stable']:
                raise RuntimeError('Source changed')
    finally:
        report['scratch_removed'] = not scratch.exists()
        args.output.parent.mkdir(parents=True, exist_ok=True)
        write_json(args.output, report)


if __name__ == '__main__':
    main()
