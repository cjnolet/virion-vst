#!/usr/bin/env python3
"""Check actual TI2 canonical source initialization against original firmware execution."""
import argparse
import importlib.metadata
import json
import subprocess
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
    cohort.add_argument('--custom-lfo', action='store_true',
                        help='Check the original P4F579 callback with current canonical descriptors/sample words')
    cohort.add_argument('--matrix', action='store_true',
                        help='Check uncut P564CB with positive/null C79 source-to-pan routes')
    cohort.add_argument('--matrix-controllers', action='store_true',
                        help='Check fourteen C79 controller/LFO/Panorama targets with explicit current custom-selector0')
    args = parser.parse_args()
    if args.output.exists():
        raise RuntimeError('Use a fresh receipt')
    root = Path(__file__).resolve().parents[1]
    original_source = 'comparison/reference/lfo_custom_canonical_check.cpp' if args.custom_lfo else 'comparison/reference/canonical_source_initialization_check.cpp'
    matrix_mode = args.matrix or args.matrix_controllers
    if matrix_mode:
        original_source = 'comparison/reference/canonical_source_matrix_check.cpp'
    native_source = 'tests/ti2_lfo_custom_canonical_test.cpp' if args.custom_lfo else 'tests/ti2_canonical_source_voice_init_test.cpp'
    frozen = [root / p for p in (
        'include/virion/ti2_canonical_source_voice_init.hpp',
        'include/virion/ti2_program_context.hpp',
        'include/virion/ti2_lfo_word_source.hpp',
        'include/virion/ti2_shared_noise_owner.hpp',
        'include/virion/ti2_oscillator_source_init.hpp',
        original_source,
        native_source,
        'research/check_canonical_source_voice_init.py')]
    before = {str(p.relative_to(root)): sha256(p) for p in frozen}
    if matrix_mode:
        for path in sorted((root / 'include/virion').glob('*.hpp')):
            before[str(path.relative_to(root))] = sha256(path)
            if path not in frozen:
                frozen.append(path)
    scope = ('Actual P4F579 with physical low16 descriptor aliases and current sample words; not complete source/matrix rendering'
             if args.custom_lfo else 'Actual uncut564CB canonical source initializer with zeroC79 dispatch gate; enabled matrix join remains distinct')
    if args.matrix:
        scope = 'Actual uncut P564CB with positive/null C79 source-to-pan routes; not all matrix destinations or ordinary playback'
    if args.matrix_controllers:
        scope = 'Actual uncut P564CB with fourteen controller/LFO/Panorama destinations and explicitly authored current custom-selector0; not all program states or ordinary playback'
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
            if matrix_mode:
                from extract_primary_control_receivers import recover as primary_resource
                from extract_lfo_control import recover as lfo_resource
                from extract_part_control import recover as envelope_resource
                from extract_noise_color import recover as noise_resource
                from extract_matrix_word_resources import resource as matrix_resource
                primary, metadata = primary_resource(memory)
                lfo, lfo_metadata = lfo_resource(memory)
                envelope, _, envelope_metadata = envelope_resource(memory)
                if metadata != lfo_metadata or metadata != envelope_metadata:
                    raise RuntimeError('Resource receiver metadata disagree')
                for name, data in (('primary', primary), ('metadata', metadata),
                                   ('lfo', lfo), ('envelope', envelope),
                                   ('noise', noise_resource(memory)[0]),
                                   ('matrix', matrix_resource(memory))):
                    path = scratch / name
                    path.write_bytes(data)
                    resources.append(path)
                report['resource_sha256'] = {p.name: sha256(p) for p in resources}
            cpu = args.original_source / 'source/cpu/dsp56300/source'
            libs = args.original_build / 'dsp'
            libraries = [libs / p for p in ('dsp56kEmu/libdsp56kEmu.a',
                                            'dsp56kBase/libdsp56kBase.a', 'asmjit/libasmjit.a')]
            report['libraries_sha256'] = {str(p.relative_to(args.original_build)): sha256(p) for p in libraries}
            report['dependency_install'] = json.loads(importlib.metadata
                .distribution('freqheads-dsp-lab').read_text('direct_url.json'))
            flags = ['-std=c++17', '-Wall', '-Wextra', '-Werror', '-pedantic',
                     '-I' + str(root / 'include'), '-I' + str(get_include()),
                     '-isystem', '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
            flags += ['-O1', '-fsanitize=undefined', '-fno-sanitize-recover=all'] if args.ubsan else ['-O2']
            original, native = scratch / 'original', scratch / 'native'
            commands = [
                ('original-build', ['c++', *flags, '-DDSP56300_DEBUGGER=0', '-DASMJIT_STATIC',
                                    '-isystem', cpu, '-isystem', cpu / 'asmjit/src',
                                    root / original_source,
                                    *libraries, '-lpthread', '-o', original]),
                ('original', [original, seed, *resources, *(['controllers'] if args.matrix_controllers else [])]),
                ('native-build', ['c++', *flags, root / native_source,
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
                    if result.stdout.count('MMU based DSP memory setup successful') != 1 or 'fallback' in result.stdout.lower():
                        raise RuntimeError('Genuine MMU mapping required')
            report['source_stable'] = before == {str(p.relative_to(root)): sha256(p) for p in frozen}
            if not report['source_stable']:
                raise RuntimeError('Source changed')
    finally:
        report['scratch_removed'] = not scratch.exists()
        args.output.parent.mkdir(parents=True, exist_ok=True)
        write_json(args.output, report)


if __name__ == '__main__':
    main()
