#!/usr/bin/env python3
"""Verify a quiet original TI2 tempo-publication call at its actual return."""

import argparse
import importlib.metadata
import json
from pathlib import Path
import sys

from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace, run_case

from extract_effect_presets import extract


FIRMWARE = '8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a'
PIN = 'a5805e7b7645f9d62a6ecd4030991bab52bf9edf'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('firmware', 'original-source', 'original-build', 'output'):
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--ubsan', action='store_true')
    args = parser.parse_args()
    if args.output.exists():
        parser.error('Use a fresh private receipt')
    root = Path(__file__).resolve().parents[1]
    sys.path.insert(0, str(root / 'comparison'))
    from reference_diagnostics import check_reference_log

    source = root / 'comparison/reference/canonical_tempo_publication_check.cpp'
    header = root / 'include/virion/ti2_canonical_tempo_publication.hpp'
    cpu = args.original_source.resolve() / 'source/cpu/dsp56300/source'
    build = args.original_build.resolve()
    provenance = build / 'provenance.json'
    names = ('dsp/dsp56kEmu/libdsp56kEmu.a', 'dsp/dsp56kBase/libdsp56kBase.a', 'dsp/asmjit/libasmjit.a')
    libraries = [build / name for name in names]
    dependency = json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json'))
    report = {
        'scope': 'Actual TI2 P53107/P5311C/P50EEB through return at P53109',
        'firmware_sha256': sha256(args.firmware), 'reference_provenance_sha256': sha256(provenance),
        'library_sha256': dict(zip(names, map(sha256, libraries))),
        'source_sha256': {p.name: sha256(p) for p in (Path(__file__), header, source)},
        'dsp_lab_revision': dependency['vcs_info']['commit_id'], 'ubsan': args.ubsan,
        'runs': [],
    }
    scratch = None
    try:
        identity = json.loads(provenance.read_text())
        if (report['firmware_sha256'] != FIRMWARE or report['dsp_lab_revision'] != PIN or
                not identity['source_stable'] or identity['libraries_sha256'] != report['library_sha256'] or
                identity['mode_probe']['stdout'] != 'PASS g_useJIT=false FORCE_INTERPRETER\n' or
                any(sha256(cpu / name) != digest for name, digest in identity['source_sha256'].items())):
            raise RuntimeError('Use the pinned tools, original firmware and matching interpreter sources')
        _, _, memory, _ = extract(args.firmware.read_bytes())
        program = memory['EXTERNAL'] | memory['P']
        with audio_workspace() as scratch:
            seed = scratch / 'publication-seed'
            addresses = (*range(0x53107, 0x53109), *range(0x5311c, 0x5313a),
                         *range(0x53842, 0x53844), 0x50eeb)
            seed.write_text(''.join(f'{at:x} {program[at]:x}\n' for at in addresses))
            report['seed_sha256'] = sha256(seed)
            binary = scratch / 'publication-check'
            optimization = ['-O2']
            if args.ubsan:
                optimization += ['-fsanitize=undefined', '-fno-sanitize-recover=all']
            flags = ['c++', *optimization, '-std=c++17', '-Wall', '-Wextra', '-Werror', '-pedantic',
                     '-DDSP56K_FORCE_INTERPRETER', '-DDSP56300_DEBUGGER=0', '-DASMJIT_STATIC',
                     '-I', root / 'include', '-I', get_include(), '-isystem', cpu,
                     '-isystem', cpu / 'asmjit/src']
            if sys.platform == 'darwin':
                flags += ['-isystem', '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
            for name, command in (('build', [*flags, source, *libraries, '-lpthread', '-o', binary]),
                                  ('comparison', [binary, seed])):
                result = run_case(command, capture_output=True, text=True, timeout=120)
                report['runs'].append(dict(name=name, argv=list(map(str, command)), exit=result.returncode,
                                           stdout=result.stdout, stderr=result.stderr))
                print(result.stdout, result.stderr, sep='', end='', flush=True)
                if result.returncode or result.stderr:
                    raise RuntimeError(name + ' failed')
                if name == 'comparison':
                    log = scratch / 'reference.log'
                    log.write_text(result.stdout)
                    notices = [line for line in result.stdout.splitlines()
                               if 'mmu' in line.lower() or 'fallback' in line.lower()]
                    if notices != ['MemoryBuffer@213: MMU based DSP memory setup successful']:
                        raise RuntimeError('The original must initialize one genuine MMU mapping')
                    report['diagnostics'] = dict(check_reference_log(log), mmu_mappings=1)
            if any(sha256(p) != report['source_sha256'][p.name] for p in (Path(__file__), header, source)):
                raise RuntimeError('Tempo comparison source changed during verification')
    finally:
        report['scratch_removed'] = scratch is None or not scratch.exists()
        write_json(args.output, report)


if __name__ == '__main__':
    main()
