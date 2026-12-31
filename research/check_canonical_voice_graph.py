#!/usr/bin/env python3
"""Check the complete canonical TI2 voice graph against original firmware execution."""
import argparse
import importlib.metadata
import json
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
    parser.add_argument('--replay', action='store_true')
    parser.add_argument('--packed', action='store_true')
    parser.add_argument('--work-call', action='store_true')
    parser.set_defaults(primary=True)
    args = parser.parse_args()
    if args.output.exists():
        raise RuntimeError('Use a fresh receipt')
    root = Path(__file__).resolve().parents[1]
    component = 'canonical_work_voice_graph' if args.work_call else 'canonical_voice_graph'
    sys.path.insert(0, str(root / 'comparison'))
    from reference_diagnostics import check_reference_log
    frozen = [root / 'Makefile', root / 'comparison/reference_diagnostics.py', *sorted((root / 'include/virion').glob('*.hpp')),
              root / ('comparison/reference/' + component + '_check.cpp'),
              root / 'tests/ti2_canonical_primary_frontend_test.cpp',
              Path(__file__).resolve(), *sorted((root / 'research').glob('extract_*.py'))]
    if args.work_call:
        frozen.append(root / 'tests/ti2_canonical_work_voice_graph_test.cpp')
    before = {str(p.relative_to(root)): sha256(p) for p in frozen}
    report = dict(scope=('Actual P0F59 supervisor work call through native 563DD/56421 voice graph and P0F60/P55267 return; retained canonical RAM and native continuation scratch, not all volatile firmware registers; no normal renderer activation claim' if args.work_call else 'Actual 563DD/56421 voice graph caller through source, OSC3, filter/output passes and return; native retained memory; no normal renderer activation claim'),
                  source_sha256=before, runs=[], ubsan=args.ubsan,
                  cohort=dict(seed=100022,fixture_scenes=1024,visits=4096,primary_pipeline=True,
                              quality_shifts=list(range(8)),source_frames=512,
                              active_secondary_replay=args.replay,packed_physical=args.packed,
                              part_identities=[0x72040,0x74040] if args.primary else [0x72040,0x2000],
                              source_code_epoch='ordinary' if args.primary else None,
                              consecutive_visits_at_most=4,physical_identities=55,
                              matrix_destinations=[1,10,68,80,136,67,79,135,71,83,69,81,72,84],
                              native_memory='Independent genuine-MMU fresh fixture plus loader/initializer stores and native journals; no post-visit reference feedback',
                              incoming_sr=0,linear_modifiers=list(range(6))))
    scratch = None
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
            resources = []
            for name, data in (('primary', primary), ('metadata', metadata), ('lfo', lfo),
                               ('envelope', envelope), ('noise', noise_resource(memory)[0]),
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
                                    root / ('comparison/reference/' + component + '_check.cpp'),
                                    *libraries, '-lpthread', '-o', original]),
                ('original', [original, seed, *resources, str(int(args.replay)+2*int(args.packed))]),
                ('native-build', ['c++', *flags, root / 'tests/ti2_canonical_primary_frontend_test.cpp',
                                  root / 'tests/allocation_probe.cpp', '-o', native]),
                ('native', [native])]
            if args.work_call:
                staged = scratch / 'staged-native'
                commands += [
                    ('staged-native-build', ['c++', *flags, root / 'tests/ti2_canonical_work_voice_graph_test.cpp',
                                             root / 'tests/allocation_probe.cpp', '-o', staged]),
                    ('staged-native', [staged])]
            for name, command in commands:
                try:
                    result = subprocess.run(list(map(str, command)), capture_output=True, text=True, timeout=1800)
                except subprocess.TimeoutExpired as failure:
                    def decoded(value):
                        return value.decode(errors='replace') if isinstance(value, bytes) else value
                    report['runs'].append(dict(name=name, command=list(map(str, command)),
                                               timeout_seconds=1800, stdout=decoded(failure.stdout),
                                               stderr=decoded(failure.stderr)))
                    raise
                report['runs'].append(dict(name=name, command=list(map(str, command)),
                                           exit=result.returncode, stdout=result.stdout, stderr=result.stderr))
                if name.endswith('-build') and result.returncode == 0:
                    report.setdefault('binary_sha256', {})[name] = sha256(Path(command[command.index('-o') + 1]))
                print(name, result.returncode, result.stdout[-2000:], result.stderr[-2000:], flush=True)
                if result.returncode or result.stderr:
                    raise RuntimeError(name + ' failed')
                if name == 'original':
                    log = scratch / 'reference.log'
                    log.write_text(result.stdout + result.stderr)
                    report['reference_diagnostics'] = check_reference_log(log)
                    if result.stdout.count('MMU based DSP memory setup successful') != 1 or 'fallback' in result.stdout.lower():
                        raise RuntimeError('Genuine MMU mapping required')
            report['source_stable'] = before == {str(p.relative_to(root)): sha256(p) for p in frozen}
            if not report['source_stable']:
                raise RuntimeError('Source changed')
    finally:
        report['scratch_removed'] = scratch is None or not scratch.exists()
        args.output.parent.mkdir(parents=True, exist_ok=True)
        write_json(args.output, report)


if __name__ == '__main__':
    main()
