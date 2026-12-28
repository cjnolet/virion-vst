"""Bounded TI2 Noise Color snapshot leads; no original DSP/state writes."""
import argparse
import importlib.util
import json
import subprocess
from pathlib import Path

from dsp_lab.firmware import Dsp56300Backend, WordFormat, WordReader
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace, run_case
from bank import decode_single
from calibrate_reference import sine_patch
from osc_filter_ablation import OVERRIDES, current_single, encode
from source_isolation import FIXED
from reference_diagnostics import check_reference_log

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'private/edm-parity-round5-root'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--warp-table', action='store_true', help='Capture the distinct Y-space Noise Color warp lookup as well')
    parser.add_argument('--attempt', default='', help='Distinct retained attempt label (letters/digits/hyphens)')
    parser.add_argument('--colors', nargs='+', type=int, default=[0,64,127], choices=range(128))
    args = parser.parse_args()
    if args.attempt and not all(c.isalnum() or c == '-' for c in args.attempt):
        parser.error('invalid attempt label')
    old = ROOT.parent / 'virion-edm-parity-round3-256/private/edm-parity-round3-256/rr18-inspection'
    helper = old / 'memory-trace'
    manifest = json.loads((old / 'build-manifest.json').read_text())
    assert sha256(helper) == manifest['binary_sha256']
    assert sha256(old / 'memory-trace-readback.cpp') == manifest['helper_sha256']
    config = json.loads((OUT / 'campaign.json').read_text())
    previous = json.loads(Path(config['reference_manifest']).read_text())
    firmware = Path.home() / 'Documents/New project 2/virion-mpc/private/ostirus/Access Virus TI.bin'
    assert sha256(firmware) == previous['firmware_sha256']
    spec = importlib.util.spec_from_file_location('virion_parameter_mapper', ROOT / 'research/map_parameter_handlers.py')
    mapper = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mapper)
    disassembler = Path.home() / 'Documents/New project 2/virion-mpc/build/reference/ti2-disassemble'
    backend = Dsp56300Backend(executable=disassembler)
    template = sine_patch()
    name, raw = decode_single(template)
    raw = bytearray(raw)
    for i, v in {**OVERRIDES, **FIXED, 0:12, 36:0, 37:127, 40:127, 91:100}.items():
        raw[i] = v
    report = dict(scope='Read-only DSP-thread-safe snapshot leads, not sample-exact taps or universal owner proof',
                  helper_sha256=sha256(helper), helper_manifest_sha256=sha256(old/'build-manifest.json'),
                  firmware_sha256=sha256(firmware), disassembler_sha256=sha256(disassembler),
                  script_sha256=sha256(Path(__file__)), rows=[])
    stem = 'noise-warp-inspection' if args.warp_table else 'noise-coefficient-inspection'
    result = OUT / (stem + ('-' + args.attempt if args.attempt else '') + '.json')
    assert not result.exists()
    for color in args.colors:
        row = dict(color_raw=color)
        intended = bytearray(raw)
        intended[39] = color
        with audio_workspace() as work:
            try:
                patch, prefix = work/'patch.syx', work/'snapshot'
                patch.write_bytes(encode(intended, template))
                row['patch_sha256'] = sha256(patch)
                with (work/'trace.log').open('w') as stream:
                    run_case([helper,firmware,patch,prefix],stdout=stream,stderr=subprocess.STDOUT,timeout=120,check=True)
                row['diagnostics'] = check_reference_log(work/'trace.log',require_mmu=True)
                _,actual=decode_single(current_single(Path(str(prefix)+'-current.syx').read_bytes(),name))
                row['readback_differences']={i:[a,b] for i,(a,b) in enumerate(zip(intended,actual)) if a!=b}
                assert bytes(intended)==actual
                xp,yp,pp=[Path(str(prefix)+'-held-'+area+'.bin') for area in ('x','y','p')]
                mapped=mapper.describe(xp.read_bytes(),patch.read_bytes())
                assert mapped['matching_input_values']==512
                row['handlers']=[v for v in mapped['entries'] if v['parameter_offset'] in (37,39)]
                x,y,p=[WordReader(path.read_bytes(),WordFormat(4,24,'little')) for path in (xp,yp,pp)]
                row['private_noise_program_words']={hex(a):p[a] for lo,hi in [(0x1a8,0x1b4),(0x4fe5b,0x4fe7e),(0x503b0,0x5040f)] for a in range(lo,hi)}
                row['private_watched_words']={area:{hex(a):reader[a] for lo,hi in ranges for a in range(lo,hi)}
                    for area,reader,ranges in [('X',x,[(0x46ac4,0x46ada),(0x484b7,0x484b8),(0x54130,0x54138)]),
                                              ('Y',y,([(0x46ac4,0x46adc)] if args.warp_table else [])+[(0x46cc1,0x46d05),(0x4856e,0x4856f)])]}
                listing=[]
                for h in row['handlers']:
                    address=h['entry_candidate'];listing.append('\n; RAW '+str(h['parameter_offset'])+' HANDLER LEAD\n')
                    for inst in backend.disassemble(p[address:address+80],base_address=address):
                        listing.append(f'{inst.address:06x} '+','.join(f'{w:06x}' for w in inst.words)+' '+inst.text+'\n')
                target=OUT/f'noise-handlers-{"warp-" if args.warp_table else ""}{color}.asm';target.write_text(''.join(listing))
                row['listing_sha256']=sha256(target)
                row['snapshot_sha256']={path.name:sha256(path) for path in work.glob('snapshot*')}
                row['valid']=True
            except (AssertionError,ValueError,RuntimeError,subprocess.SubprocessError) as error:
                row.update(valid=False,error=str(error),logs={p.name:p.read_text().splitlines() for p in work.glob('*.log')})
        row['scratch_removed']=not work.exists();report['rows'].append(row);write_json(result,report)
        print(color,row['valid'],row.get('error',''),flush=True)
        if not row['valid']:raise SystemExit(1)


if __name__ == '__main__':
    main()
