#!/usr/bin/env python3
"""Check actual TI2 canonical program supervisor against original firmware execution."""
import argparse
import importlib.metadata
import json
import subprocess
import importlib.util
from pathlib import Path

from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('firmware', 'original-source', 'original-build', 'output'):
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--ubsan', action='store_true')
    parser.add_argument('--force-interpreter', action='store_true')
    component_group = parser.add_mutually_exclusive_group()
    component_group.add_argument('--special-audio', action='store_true',
                                 help='Check uncut special audio owners and their E65 dispatch')
    component_group.add_argument('--buffer-owner', action='store_true',
                                 help='Check original source-buffer ownership and swap calls')
    component_group.add_argument('--cache-workspace', action='store_true',
                                 help='Check joined cache preparation, restore, budget and aging frontiers')
    component_group.add_argument('--cache-service', action='store_true',
                                 help='Check staged cache CPU/resource/FFT composition and genuine DMA events')
    args = parser.parse_args()
    if args.output.exists():
        raise RuntimeError('Use a fresh receipt')
    root = Path(__file__).resolve().parents[1]
    spec = importlib.util.spec_from_file_location('virion_reference_diagnostics', root / 'comparison/reference_diagnostics.py')
    diagnostics = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(diagnostics)
    component = ('cache_service' if args.cache_service else 'cache_workspace' if args.cache_workspace else 'buffer_owner' if args.buffer_owner
                 else 'special_audio' if args.special_audio else 'program_supervisor')
    frozen = [root / p for p in (
        'include/virion/ti2_canonical_program_supervisor.hpp',
        'include/virion/ti2_canonical_special_audio.hpp',
        'include/virion/ti2_canonical_pending_activation.hpp',
        'include/virion/ti2_canonical_buffer_owner.hpp',
        'include/virion/ti2_canonical_cache_workspace.hpp',
        'include/virion/ti2_canonical_cache_resources.hpp',
        'include/virion/ti2_canonical_cache_service.hpp',
        'include/virion/ti2_canonical_resources.hpp',
        'include/virion/ti2_wave_cache_service.hpp',
        'include/virion/ti2_wave_cache_producer.hpp',
        'include/virion/ti2_wave_cache_fft.hpp',
        'include/virion/ti2_resource_completion.hpp',
        'include/virion/ti2_program_context.hpp',
        'include/virion/ti2_canonical_allocation.hpp',
        'include/virion/ti2_canonical_program_context.hpp',
        'include/virion/ti2_canonical_clock.hpp',
        'include/virion/ti2_canonical_budget_primitives.hpp',
        'include/virion/ti2_canonical_geometry.hpp',
        'include/virion/ti2_canonical_activation.hpp',
        'include/virion/ti2_canonical_part_context.hpp',
        'include/virion/ti2_canonical_bus.hpp',
        'include/virion/ti2_canonical_frame_service.hpp',
        'include/virion/ti2_canonical_retirement.hpp',
        'include/virion/ti2_canonical_frontpanel.hpp',
        'include/virion/ti2_canonical_held_note.hpp',
        'include/virion/ti2_canonical_resource_release.hpp',
        'include/virion/ti2_canonical_linked_shrink.hpp',
        'include/virion/ti2_canonical_registers.hpp',
        'comparison/reference/canonical_program_supervisor_check.cpp',
        'tests/ti2_canonical_program_supervisor_test.cpp',
        'tests/ti2_canonical_work_transition_test.cpp',
        'tests/ti2_canonical_alternate_voice_test.cpp',
        'tests/ti2_canonical_pending_activation_test.cpp',
        'tests/ti2_canonical_cache_workspace_test.cpp',
        'tests/ti2_canonical_cache_resources_test.cpp',
        'tests/ti2_canonical_cache_service_test.cpp',
        'tests/allocation_probe.cpp',
        'tests/allocation_probe.hpp',
        'research/check_canonical_program_supervisor.py')]
    if args.special_audio or args.buffer_owner or args.cache_workspace or args.cache_service:
        frozen += [root / ('comparison/reference/canonical_' + component + '_check.cpp'),
                   root / ('tests/ti2_canonical_' + component + '_test.cpp')]
    before = {str(p.relative_to(root)): sha256(p) for p in frozen}
    scope = ('Staged native5FBAB CPU/resource/FFT composition in declared ordinary-mode fixtures, full physical memory/registers, actual R7 observations and genuine DMA events; not ordinary Engine activation or complete control mapping'
             if args.cache_service else 'Uncut P53E34/P53E14 and E65 special audio dispatch, full physical RAM and register comparison; no full frame, ordinary streaming or hardware timing claim'
             if args.special_audio else 'Uncut P5CC42/P5CC9F source-buffer selection, ownership and copies, full physical RAM and register comparison; no full frame or hardware timing claim'
             if args.buffer_owner else 'Original P5FDFB/P5FDB1, joined P5FC2A preparation, restore-to-resource, entry/frame budget and aging through authentic continuations, full physical RAM and registers; not complete5FBAB or ordinary streaming'
             if args.cache_workspace else 'Uncut supervisor helpers including work transitions, linked graph allocation, alternate voice scheduling, pending activation and actual empty graphs; DE0body declared stop at53859 before tail, no full frame/dynamic node or async timing claim')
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
            cpu = args.original_source / 'source/cpu/dsp56300/source'
            libs = args.original_build / 'dsp'
            libraries = [libs / p for p in ('dsp56kEmu/libdsp56kEmu.a',
                                            'dsp56kBase/libdsp56kBase.a', 'asmjit/libasmjit.a')]
            report['force_interpreter'] = args.force_interpreter
            if args.force_interpreter:
                provenance = args.original_build / 'provenance.json'
                report['reference_build_provenance_sha256'] = sha256(provenance)
                backend = json.loads(provenance.read_text())
                if not backend['source_stable']:
                    raise RuntimeError('Reference source changed during its build')
                for name, wanted in backend['source_sha256'].items():
                    if sha256(cpu / name) != wanted:
                        raise RuntimeError('Reference source/header differs from build provenance')
                recorded = backend['libraries_sha256']
                for library in libraries:
                    if sha256(library) != recorded[str(library.relative_to(args.original_build))]:
                        raise RuntimeError('Reference archive differs from interpreter build provenance')
            report['libraries_sha256'] = {str(p.relative_to(args.original_build)): sha256(p) for p in libraries}
            report['dependency_install'] = json.loads(importlib.metadata
                .distribution('freqheads-dsp-lab').read_text('direct_url.json'))
            flags = ['-std=c++17', '-Wall', '-Wextra', '-Werror', '-pedantic',
                     '-I' + str(root / 'include'), '-I' + str(get_include()),
                     '-isystem', '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
            flags += ['-O1', '-fsanitize=undefined', '-fno-sanitize-recover=all'] if args.ubsan else ['-O2']
            if args.force_interpreter:
                flags += ['-DDSP56K_FORCE_INTERPRETER']
            original, native = scratch / 'original', scratch / 'native'
            original_sources = [root / ('comparison/reference/canonical_' + component + '_check.cpp')]
            if args.cache_service:
                original_sources.append(root / 'tests/allocation_probe.cpp')
            commands = [
                ('original-build', ['c++', *flags, '-DDSP56300_DEBUGGER=0', '-DASMJIT_STATIC',
                                    '-isystem', cpu, '-isystem', cpu / 'asmjit/src',
                                    *original_sources,
                                    *libraries, '-lpthread', '-o', original]),
                ('original', [original, seed]),
                ('native-build', ['c++', *flags, root / ('tests/ti2_canonical_' + component + '_test.cpp'),
                                  root / 'tests/allocation_probe.cpp', '-o', native]),
                ('native', [native])]
            if component == 'program_supervisor':
                work = scratch / 'native-work-transition'
                commands += [
                    ('native-work-build', ['c++', *flags, root / 'tests/ti2_canonical_work_transition_test.cpp',
                                           root / 'tests/allocation_probe.cpp', '-o', work]),
                    ('native-work', [work])]
                alternate = scratch / 'native-alternate-voice'
                commands += [
                    ('native-alternate-build', ['c++', *flags, root / 'tests/ti2_canonical_alternate_voice_test.cpp',
                                                root / 'tests/allocation_probe.cpp', '-o', alternate]),
                    ('native-alternate', [alternate])]
                pending = scratch / 'native-pending-activation'
                commands += [
                    ('native-pending-build', ['c++', *flags, root / 'tests/ti2_canonical_pending_activation_test.cpp',
                                              root / 'tests/allocation_probe.cpp', '-o', pending]),
                    ('native-pending', [pending])]
                cache = scratch / 'native-cache-workspace'
                commands += [
                    ('native-cache-build', ['c++', *flags, root / 'tests/ti2_canonical_cache_workspace_test.cpp',
                                            root / 'tests/allocation_probe.cpp', '-o', cache]),
                    ('native-cache', [cache])]
                for suffix in ('resources', 'service'):
                    executable = scratch / ('native-cache-' + suffix)
                    commands += [
                        ('native-cache-' + suffix + '-build', ['c++', *flags,
                         root / ('tests/ti2_canonical_cache_' + suffix + '_test.cpp'),
                         root / 'tests/allocation_probe.cpp', '-o', executable]),
                        ('native-cache-' + suffix, [executable])]
            for name, command in commands:
                timeout = 1200 if args.cache_service and name == 'original' else 600
                result = subprocess.run(list(map(str, command)), capture_output=True, text=True, timeout=timeout)
                report['runs'].append(dict(name=name, command=list(map(str, command)),
                                           exit=result.returncode, stdout=result.stdout, stderr=result.stderr))
                print(name, result.returncode, result.stdout[-2000:], result.stderr[-2000:], flush=True)
                if result.returncode or result.stderr:
                    raise RuntimeError(name + ' failed')
                if name == 'original':
                    log = scratch / 'original.log'
                    log.write_text(result.stdout + result.stderr)
                    report['reference_diagnostics'] = diagnostics.check_reference_log(log)
                    if result.stdout.count('MMU based DSP memory setup successful') != 1 or 'fallback' in result.stdout.lower() or 'set_m@' in result.stdout or 'Configured multiple' in result.stdout:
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
