#!/usr/bin/env python3
"""Original TI2 insert-Mix contrasts using the maintained OsTIrus adapter.

This checks topology and raw receiver/readback behavior, not a native filter
replacement. Firmware and reference audio remain private and disposable.
"""
import argparse
import json
from pathlib import Path
from types import SimpleNamespace

import numpy as np
from dsp_lab.provenance import sha256,write_json
from dsp_lab.waveform import compare
from preset_control_semantics import capture,RATE,BLOCK,FRAMES,ENTRY,RELEASE,WINDOW


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--config',type=Path,required=True,
                        help='existing local user-preset measurement config with calibrated reference/firmware')
    parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--types',type=int,nargs='+',default=list(range(5,12)))
    args=parser.parse_args()
    if any(kind<5 or kind>11 for kind in args.types):parser.error('insert types must be5..11')
    args.output=args.output.resolve();args.output.mkdir(parents=True,exist_ok=False)
    config=json.loads(args.config.read_text());calibration_path=Path(config['calibration'])
    calibration=json.loads(calibration_path.read_text())
    reference,firmware=Path(config['reference']),Path(config['firmware'])
    assert calibration['passed']
    assert calibration['reference_binary_sha256']==sha256(reference)
    assert calibration['firmware_sha256']==sha256(firmware)
    protocol=dict(question='Do original TI2 insert models5..11 ignore the stored Mix endpoints?',
        reference_sha256=sha256(reference),firmware_sha256=sha256(firmware),
        calibration_sha256=sha256(calibration_path),types=args.types,
        sample_rate=RATE,block_frames=BLOCK,frames=FRAMES,note=65,velocity=100,
        note_on=ENTRY,note_off=RELEASE,steady_frames=WINDOW,
        comparisons='exact full stereo arrays at offset0; no gain/time/polarity fitting',
        reference_gates='initial/final512-byte readbacks; two MMUs; zero faults; finite non-silent audio',
        rows=[],status='running')
    write_json(args.output/'protocol.json',protocol)
    adapter=SimpleNamespace(reference=reference,firmware=firmware,output=args.output,
                            mode='static-fx',require_final_readback=True)
    try:
        for kind in args.types:
            pair=[]
            for mix in (0,127):
                controls={153:0,275:kind,276:mix,277:45,278:64,279:0,280:0,281:32}
                receipt,audio=capture(adapter,f'filterbank-type{kind}-mix{mix}',controls,100)
                assert receipt['status']=='qualified' and not receipt['readback_mismatches']
                assert not receipt['final_readback_mismatches']
                pair.append(audio)
            row=dict(type=kind,exact=bool(np.array_equal(*pair)),metrics=compare(*pair,RATE))
            protocol['rows'].append(row);write_json(args.output/'protocol.json',protocol)
            print('type',kind,'Mix endpoints exact:',row['exact'],flush=True)
        protocol['status']='pass' if all(row['exact'] for row in protocol['rows']) else 'failed-original-null'
    except Exception:
        protocol['status']='failed-reference-gate';raise
    finally:write_json(args.output/'protocol.json',protocol)
    if protocol['status']!='pass':raise SystemExit(2)


if __name__=='__main__':main()
