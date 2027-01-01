#!/usr/bin/env python3
"""Observe original TI2 ESAI transmit frames with the original consumers active."""

import argparse
from collections import deque
import importlib.metadata
import importlib.util
import json
from pathlib import Path
import shutil

from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace, run_case

from extract_biquad_denominator import FIRMWARE_SHA256


BASELINE_SCENARIOS = ('boot', 'idle', 'single', 'multi-load', 'multi-held')
SCENARIOS = (*BASELINE_SCENARIOS, 'multi-analog')
ARCHIVES = ('virus/libvirusLib.a', 'synth/libsynthLib.a', 'resample/libresample.a',
            'base/libbaseLib.a', 'dsp/dsp56kEmu/libdsp56kEmu.a',
            'dsp/dsp56kBase/libdsp56kBase.a', 'dsp/asmjit/libasmjit.a')
MAC_STDLIB = '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('firmware', 'original-source', 'output'):
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--original-build', type=Path,
                        help='Existing candidate JIT build. Otherwise build the matching sources in scratch.')
    parser.add_argument('--cmake', default='cmake')
    parser.add_argument('--ninja', default='ninja')
    parser.add_argument('--jobs', type=int, default=4)
    parser.add_argument('--rates', type=int, nargs='+', choices=(44100, 48000), default=(44100, 48000))
    parser.add_argument('--scenarios', nargs='+', choices=SCENARIOS, default=BASELINE_SCENARIOS)
    parser.add_argument('--usb-configuration', choices=('default', '0', '1', '2'), default='default')
    parser.add_argument('--trace-writers', action='store_true',
                        help='Observe writes through local copies of the original ESAI and DMA methods.')
    args = parser.parse_args()
    if args.output.exists() or sha256(args.firmware) != FIRMWARE_SHA256:
        parser.error('Use a fresh receipt and the expected local TI2 firmware')

    root = Path(__file__).resolve().parents[1]
    original = args.original_source.resolve()
    virus = original / 'source/axel/virusLib'
    cpu = original / 'source/cpu/dsp56300/source'
    source = root / 'comparison/reference/canonical_esai_live_lanes_check.cpp'
    diagnostics = importlib.util.spec_from_file_location('diagnostics', root / 'comparison/reference_diagnostics.py')
    module = importlib.util.module_from_spec(diagnostics)
    diagnostics.loader.exec_module(module)
    dependencies = [source, *virus.glob('device.*'), *virus.glob('dspMultiTI.*'),
                    *virus.glob('microcontroller.*'), *virus.glob('dspSingle.*'),
                    *cpu.glob('dsp56kEmu/esai.*'), *cpu.glob('dsp56kEmu/dma.*')]
    frozen = {str(path): sha256(path) for path in dependencies}
    dependency = json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json'))
    pin = 'a5805e7b7645f9d62a6ecd4030991bab52bf9edf'
    if dependency.get('vcs_info', {}).get('commit_id') != pin:
        parser.error('Use the DSP Lab revision pinned by Virion')
    report = dict(scope='Original callbacks with no audio artifact. Each rate/scenario boots independently.',
                  firmware_sha256=FIRMWARE_SHA256, driver_sha256=sha256(Path(__file__)),
                  source_sha256=frozen, runs=[], dependency_install=dependency)
    scratch = None
    try:
        with audio_workspace() as scratch:
            checkout = original / 'source'
            build = args.original_build.resolve() if args.original_build else scratch / 'reference-build'

            def run(name, command, timeout):
                log = scratch / (name + '.log')
                result = dict(name=name, command=list(map(str, command)))
                report['runs'].append(result)
                try:
                    with log.open('w') as stream:
                        process = run_case(command, stdout=stream, stderr=stream, text=True, timeout=timeout)
                    result['exit'] = process.returncode
                finally:
                    if log.exists():
                        result['log_sha256'] = sha256(log)
                        with log.open() as stream:
                            tail = deque(stream, maxlen=8)
                        result['tail'] = [line.rstrip()[:240] for line in tail]
                return result, log

            if not args.original_build:
                cmake = shutil.which(args.cmake)
                ninja = shutil.which(args.ninja)
                if not cmake or not ninja:
                    raise RuntimeError('CMake and Ninja are required to build a fresh original closure')
                steps = [('configure', [cmake, '-S', root / 'comparison/reference', '-B', build, '-G', 'Ninja',
                                        f'-DCMAKE_MAKE_PROGRAM={ninja}', f'-DGEARMULATOR_SOURCE={original}',
                                        '-DCMAKE_BUILD_TYPE=Release', '-DDSP56K_FORCE_INTERPRETER=OFF',
                                        f'-DCMAKE_CXX_FLAGS=-isystem {MAC_STDLIB}']),
                         ('closure', [cmake, '--build', build, '--target', 'ti2-reference', '-j', str(args.jobs)])]
                for name, command in steps:
                    record, _ = run(name, command, 480)
                    if record['exit']:
                        raise RuntimeError(name + ' failed')
            cache = build / 'CMakeCache.txt'
            settings = cache.read_text().splitlines()
            if ('DSP56K_FORCE_INTERPRETER:BOOL=OFF' not in settings or
                    'DSP56300_DEBUGGER:BOOL=OFF' not in settings):
                raise RuntimeError('Matching JIT and debugger-off closure required')
            archives = [build / name for name in ARCHIVES]
            report['cache_sha256'] = sha256(cache)
            report['libraries_sha256'] = {str(path): sha256(path) for path in archives}

            overlay = scratch / 'overlay/virusLib'
            overlay.mkdir(parents=True)
            header = (virus / 'device.h').read_text()
            boundary = '\n\tprivate:\n'
            accessor = ('\n\t\tDspSingle* virionDiagnosticDsp(unsigned index) const '
                        '{ return index == 0 ? m_dsp.get() : index == 1 ? m_dsp2 : nullptr; }\n')
            if header.count(boundary) != 1:
                raise RuntimeError('Original diagnostic accessor insertion point changed')
            (overlay / 'device.h').write_text(header.replace(boundary, accessor + boundary))
            report['diagnostic_header_sha256'] = sha256(overlay / 'device.h')
            probe = scratch / source.name
            shutil.copyfile(source, probe)
            executable = scratch / 'live-esai'
            flags = ['-std=gnu++17', '-O3', '-DNDEBUG', '-DDSP56300_DEBUGGER=0', '-DASMJIT_STATIC',
                     '-I', overlay.parent, '-I', virus, '-isystem', checkout / 'axel',
                     '-isystem', checkout / 'framework', '-isystem', cpu, '-isystem', cpu / 'asmjit/src',
                     '-isystem', MAC_STDLIB]
            observer_sources = []
            if args.trace_writers:
                observer_sources = [scratch / name for name in ('esai.cpp', 'dma.cpp')]
                original_esai = (cpu / 'dsp56kEmu/esai.cpp').read_text()
                original_dma = (cpu / 'dsp56kEmu/dma.cpp').read_text()
                transmit = '\t\tm_tx[_index] = _val;'
                if original_esai.count(transmit) != 1:
                    raise RuntimeError('Original writeTX observation site changed')
                observer_sources[0].write_text(original_esai.replace('\nnamespace dsp56k',
                    '\nvoid virionObserveEsaiWrite(const dsp56k::Esai&,unsigned,unsigned,unsigned);\nnamespace dsp56k', 1)
                    .replace(transmit, '\t\tvirionObserveEsaiWrite(*this, _index, m_periph.getDSP().getPC().toWord(), _val);\n' + transmit))
                dma_target = ('\t\tif (isPeripheralAddr(_area, _addr))\n'
                              '\t\t\tdsp.getPeriph(_area)->write(_addr | 0xff0000, _value);')
                if original_dma.count(dma_target) != 1:
                    raise RuntimeError('Original DMA peripheral write observation site changed')
                observer_sources[1].write_text(original_dma.replace('\nnamespace dsp56k',
                    '\nextern thread_local const dsp56k::DmaChannel* virionActiveEsaiDMA;\nnamespace dsp56k', 1)
                    .replace(dma_target, '\t\tif (isPeripheralAddr(_area, _addr)) {\n'
                        '\t\t\tconst auto* previous=virionActiveEsaiDMA;\n'
                        '\t\t\tvirionActiveEsaiDMA=this;\n'
                        '\t\t\tdsp.getPeriph(_area)->write(_addr | 0xff0000, _value);\n'
                        '\t\t\tvirionActiveEsaiDMA=previous;\n\t\t}'))
                report['observer_source_sha256'] = {path.name: sha256(path) for path in observer_sources}
                flags += ['-I', cpu / 'dsp56kEmu']
            record, _ = run('probe-build', ['c++', *flags, probe, *observer_sources, *archives[:4], '-ldl',
                                            '-framework', 'CoreAudio', *archives[4:], '-lpthread', '-o', executable], 120)
            if record['exit']:
                raise RuntimeError('Original probe build failed')
            report['binary_sha256'] = sha256(executable)

            for rate in args.rates:
                for scenario in args.scenarios:
                    name = f'{rate}-{scenario}'
                    record, log = run(name, [executable, args.firmware.resolve(), str(rate), scenario,
                                             args.usb_configuration], 120)
                    phase = 'construction'
                    faults_by_phase = {}
                    mapping_notices = []
                    census = None
                    with log.open() as stream:
                        for line in stream:
                            if 'mmu' in line.lower() or 'fallback' in line.lower():
                                mapping_notices.append(line.rstrip()[:240])
                            if line.startswith('PHASE '):
                                phase = line.strip().split()[-1]
                            elif 'DSP 56300 ERROR:' in line or 'runs as ILLEGAL' in line:
                                faults_by_phase[phase] = faults_by_phase.get(phase, 0) + 1
                            elif line.startswith('{"sample_rate":'):
                                census = json.loads(line)
                    record['faults_by_phase'] = faults_by_phase
                    record['mapping_notices'] = mapping_notices
                    try:
                        record['diagnostics'] = module.check_reference_log(log, require_mmu=True)
                        if (record['exit'] or census is None or census['sample_rate'] != rate or
                                census['scenario'] != scenario or census['usb_configuration'] != args.usb_configuration):
                            raise ValueError('Invalid original probe or receipt')
                        record['admitted'] = True
                        record['census'] = census
                    except ValueError as error:
                        record['admitted'] = False
                        record['rejection'] = str(error).replace(str(log), log.name)
                    print(name, 'PASS' if record['admitted'] else record['rejection'], flush=True)

            sources_stable = all(sha256(Path(path)) == expected for path, expected in frozen.items())
            libraries_stable = all(sha256(Path(path)) == expected for path, expected in report['libraries_sha256'].items())
            report['inputs_stable'] = sources_stable and libraries_stable and sha256(args.firmware) == FIRMWARE_SHA256
            cases = [record for record in report['runs'] if 'admitted' in record]
            report['admitted'] = report['inputs_stable'] and all(record['admitted'] for record in cases)
    finally:
        report['scratch_removed'] = scratch is None or not scratch.exists()
        args.output.parent.mkdir(parents=True, exist_ok=True)
        write_json(args.output, report)
    return 0 if report['admitted'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
