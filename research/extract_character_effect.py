#!/usr/bin/env python3
"""Build the private playback resource using authentic TI2 coefficient helpers.

Original firmware executes only in this offline builder. Requires provenance-
verified interpreter archives and read-only two-DSP live-rate contexts. The
result is local/private; production consumes tables through native C++ only.
"""
import argparse
import json
import struct
import subprocess
from pathlib import Path

from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace
from extract_effect_presets import extract, require
from extract_biquad_denominator import FIRMWARE_SHA256
from extract_character_profiles import recover
from extract_character_coefficients import plan, parse_output
from extract_character_widener import recover as widener
from extract_character_cabinet import recover as cabinet


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('firmware', 'original-source', 'original-build', 'context-44100',
                 'context-48000', 'output'):
        p.add_argument('--' + name, type=Path, required=True)
    a = p.parse_args()
    require(not a.output.exists(), 'Use a fresh private output')
    require(sha256(a.firmware) == FIRMWARE_SHA256, 'Unrecognized TI2 firmware')
    _, _, memory, origin = extract(a.firmware.read_bytes())
    recipe = recover(memory)
    libs = [a.original_build / 'dsp' / path for path in (
        'dsp56kEmu/libdsp56kEmu.a', 'dsp56kBase/libdsp56kBase.a', 'asmjit/libasmjit.a')]
    provenance = json.loads((a.original_build / 'provenance.json').read_text())
    for lib in libs:
        require(sha256(lib) == provenance['libraries_sha256'][str(lib.relative_to(a.original_build))],
                'Reference archive provenance mismatch')
    report = dict(**origin, scope='Private Character playback resource; original helper-generated fixed banks and authenticated Widener/Cabinet data',
                  contexts={}, libraries_sha256={str(lib.relative_to(a.original_build)): sha256(lib) for lib in libs})
    with audio_workspace() as scratch:
        cpu = a.original_source / 'source/cpu/dsp56300/source'
        runner = scratch / 'coefficients'
        root = Path(__file__).resolve().parents[1]
        command = ['c++', '-std=c++17', '-O2', '-DDSP56300_DEBUGGER=0',
                   '-DDSP56K_FORCE_INTERPRETER', '-DASMJIT_STATIC',
                   '-isystem', '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1',
                   '-isystem', str(cpu), '-isystem', str(cpu / 'asmjit/src'),
                   str(root / 'comparison/reference/character_coefficients_capture.cpp'),
                   *map(str, libs), '-lpthread', '-o', str(runner)]
        subprocess.run(command, check=True, capture_output=True, text=True)
        report['runner_sha256'] = sha256(runner)
        script = scratch / 'nodes.plan'; script.write_text(plan(recipe))
        banks = []
        for rate, context in ((44100, a.context_44100), (48000, a.context_48000)):
            c = json.loads(context.read_text())
            require(c.get('schema') == 'virion-ti2-live-rate-context-v1' and
                    c.get('sample_rate') == rate and c.get('firmware_sha256') == FIRMWARE_SHA256,
                    'Wrong original live-rate context')
            require(c['diagnostics']['mmu_mappings'] == 2 and c['diagnostics']['emulator_faults'] == 0,
                    'Unqualified original context')
            rate_word = memory['EXTERNAL'][0x4f059 + (4 if rate == 48000 else 0)]
            require(c['snapshots'], 'Missing live snapshots')
            for snapshot in c['snapshots']:
                cores = snapshot['cores']
                require(len(cores) == 2 and {v['core'] for v in cores} == {0, 1} and
                        all(v['y43'] == rate_word for v in cores), 'Live rate disagrees with firmware')
            # Fixed wrappers bind their controls to the firmware's immutable
            # X1Fxx constants, never to Amount/Tune or fitted observations.
            seed = scratch / 'seed'
            with seed.open('w') as stream:
                for area, name in ((0, 'P'), (1, 'X'), (2, 'Y'), (0, 'EXTERNAL')):
                    for address, value in memory[name].items():
                        stream.write(f'{area:x} {address:x} {value:x}\n')
                stream.write(f'2 43 {rate_word:x}\n')
            result = subprocess.run([str(runner), str(seed), str(script)],
                                    check=True, capture_output=True, text=True)
            require(result.stdout.count('MMU based DSP memory setup successful') == 1 and
                    not result.stderr, 'Unqualified original coefficient execution: ' +
                    repr(result.stderr) + repr([line for line in result.stdout.splitlines()
                                              if not line.startswith(('NODE ', 'GAIN '))]))
            binary, _ = parse_output(result.stdout, rate, rate_word)
            banks.append(binary); report['contexts'][str(rate)] = sha256(context)
        w, _ = widener(memory); s, _ = cabinet(memory)
        payload = struct.pack('<4I', 0x45434856, 1, 2, 64) + b''.join(banks) + w + s
        a.output.parent.mkdir(parents=True, exist_ok=True)
        a.output.write_bytes(payload)
        report.update(resource_sha256=sha256(a.output), bytes=len(payload),
                      extractor_sha256=sha256(Path(__file__)))
    report['scratch_removed'] = not scratch.exists()
    write_json(a.output.with_suffix('.json'), report)
    print(json.dumps(dict(bytes=len(payload), sha256=report['resource_sha256'])))


if __name__ == '__main__':
    main()
