#!/usr/bin/env python3
"""Qualify native EQ/phaser registers, physical RAM and transactional contracts."""
import argparse
import importlib.metadata
import json
import subprocess
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256, write_json
from extract_effect_presets import extract, require


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('firmware', 'original-source', 'original-build', 'output'):
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--component', choices=('shelf', 'middle', 'eq', 'phaser', 'frame', 'input-gate', 'invalid-shape'), default='frame')
    for name in ('warm', 'full-memory', 'ubsan', 'asan', 'native-only', 'force-interpreter'):
        parser.add_argument('--' + name, action='store_true')
    args = parser.parse_args()
    require(not args.asan or args.native_only, 'ASan applies to the native-only gate')
    require(not args.output.exists(), 'Use a fresh receipt')
    require(sha256(args.firmware) == '8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a', 'Unknown firmware')
    root = Path(__file__).resolve().parents[1]
    files = [root / name for name in (
        'include/virion/ti2_canonical_eq_phaser_frame.hpp',
        'include/virion/ti2_canonical_shared_lfo_frame.hpp',
        'include/virion/ti2_canonical_clock.hpp', 'include/virion/ti2_canonical_registers.hpp',
        'include/virion/ti2_canonical_allocation.hpp', 'include/virion/ti2_canonical_linked_shrink.hpp',
        'include/virion/ti2_canonical_bus.hpp', 'include/virion/ti2_canonical_memory.hpp',
        'include/virion/ti2_canonical_frame_utilities.hpp', 'include/virion/ti2_canonical_note_flush_gate.hpp',
        'comparison/reference/canonical_eq_phaser_frame_check.cpp',
        'tests/ti2_canonical_eq_phaser_frame_test.cpp', 'tests/allocation_probe.cpp',
        'tests/allocation_probe.hpp', 'requirements-dsp-lab.txt')]
    files.append(Path(__file__))
    frozen = {str(p.relative_to(root)): sha256(p) for p in files}
    dependency = json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json'))
    report = dict(scope='Native EQ/phaser independently retained canonical RAM and State, actual arithmetic-mode projection, LA/LC/SC and explicit physical-RAM coverage; paused PeripheralsNop reference, no whole-renderer/hardware claim',
                  source_sha256=frozen, dsp_lab=dependency, component=args.component,
                  warm=args.warm, full_memory=args.full_memory, ubsan=args.ubsan,
                  native_only=args.native_only, asan=args.asan, runs=[],
                  reference_executed=not args.native_only,
                  instrumentation_scope='Native header and probe compiled with requested instrumentation; original prebuilt processor libraries are hash recorded and not rebuilt by this runner')
    report['shared_headers_sha256'] = {name: sha256(Path(get_include()) / 'dsp_lab' / name) for name in (
        'runtime_accumulator_flags.hpp', 'runtime_memory.hpp', 'runtime_integer.hpp',
        'runtime_addressing.hpp', 'runtime_fixed_interpolation.hpp')}
    scratch = None
    try:
        with audio_workspace() as scratch:
            flags = ['-std=c++17', '-Wall', '-Wextra', '-Werror', '-pedantic',
                     '-isystem', '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1',
                     '-I' + str(root / 'include'), '-I' + str(get_include())]
            if args.asan:
                flags += ['-O1', '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fstack-protector-strong', '-U_FORTIFY_SOURCE', '-D_FORTIFY_SOURCE=2']
            else:
                flags += ['-O1', '-fsanitize=undefined', '-fno-sanitize-recover=all'] if args.ubsan else ['-O2']
            jobs = []
            if not args.native_only:
                _, _, memory, origin = extract(args.firmware.read_bytes())
                report.update(origin)
                seed = scratch / 'seed'
                with seed.open('w') as stream:
                    for area, name in enumerate(('P', 'X', 'Y')):
                        for address, value in memory[name].items():
                            stream.write(f'{area:x} {address:x} {value:x}\n')
                    for address, value in memory['EXTERNAL'].items():
                        stream.write(f'0 {address:x} {value:x}\n')
                cpu = args.original_source / 'source/cpu/dsp56300/source'
                libraries = [args.original_build / 'dsp' / name for name in (
                    'dsp56kEmu/libdsp56kEmu.a', 'dsp56kBase/libdsp56kBase.a', 'asmjit/libasmjit.a')]
                report['libraries_sha256'] = {str(p.relative_to(args.original_build)): sha256(p) for p in libraries}
                if args.force_interpreter:
                    evidence = args.original_build / 'provenance.json'
                    require(evidence.is_file(), 'Fresh interpreter provenance required')
                    proof = json.loads(evidence.read_text())
                    require(proof.get('source_stable') and 'g_useJIT=false' in proof.get('mode_probe', {}).get('stdout', ''), 'Matching FORCE_INTERPRETER proof required')
                    require(all(proof['libraries_sha256'].get(str(p.relative_to(args.original_build))) == sha256(p) for p in libraries), 'Interpreter archive hash mismatch')
                    report['reference_provenance_sha256'] = sha256(evidence)
                    flags += ['-DDSP56K_FORCE_INTERPRETER']
                report['force_interpreter'] = args.force_interpreter
                symbols = dict(shelf='', middle='EQ_COMPONENT_MIDDLE', eq='EQ_COMPONENT_FULL',
                               phaser='EQ_COMPONENT_PHASER', frame='EQ_COMPONENT_FRAME', **{'invalid-shape': 'EQ_INVALID_SHAPE', 'input-gate': 'EQ_COMPONENT_INPUT_GATE'})
                original_flags = flags + ['-isystem', cpu, '-isystem', cpu / 'asmjit/src',
                                          '-DDSP56300_DEBUGGER=0', '-DASMJIT_STATIC']
                if symbols[args.component]:
                    original_flags += ['-D' + symbols[args.component]]
                if args.full_memory:
                    original_flags += ['-DEQ_FULL_PHYSICAL']
                if args.warm:
                    original_flags += ['-DEQ_WARM_FRAMES']
                jobs += [('original-build', ['c++', *original_flags, root / 'comparison/reference/canonical_eq_phaser_frame_check.cpp',
                                              *libraries, '-lpthread', '-o', scratch / 'original']),
                         ('original', [scratch / 'original', seed])]
            jobs += [('native-build', ['c++', *flags, root / 'tests/ti2_canonical_eq_phaser_frame_test.cpp',
                                       root / 'tests/allocation_probe.cpp', '-o', scratch / 'native']),
                     ('native', [scratch / 'native'])]
            for name, command in jobs:
                command = list(map(str, command))
                result = subprocess.run(command, capture_output=True, text=True, timeout=600)
                report['runs'].append(dict(name=name, command=command, exit=result.returncode,
                                           stdout=result.stdout, stderr=result.stderr))
                print(name, result.returncode, result.stdout[-3000:], result.stderr[-3000:], flush=True)
                require(result.returncode == 0 and not result.stderr, name + ' failed')
                if name.endswith('-build'):
                    report.setdefault('compiled_probe_sha256', {})[name] = sha256(Path(command[-1]))
                if name == 'original':
                    allowed = ('MemoryBuffer@213: MMU based DSP memory setup successful',
                               'Jit@154: No profiler detected', 'PASS nativeEQ')
                    require(result.stdout.count(allowed[0]) == 1 and all(
                        line.startswith(allowed) for line in result.stdout.splitlines()), 'Unexpected reference diagnostics')
            report['source_stable'] = frozen == {str(p.relative_to(root)): sha256(p) for p in files}
            require(report['source_stable'], 'Source changed during qualification')
    finally:
        report['scratch_removed'] = scratch is None or not scratch.exists()
        args.output.parent.mkdir(parents=True, exist_ok=True)
        write_json(args.output, report)


if __name__ == '__main__':
    main()
