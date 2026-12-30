#!/usr/bin/env python3
"""Fixed Character original-firmware controls through calibrated OsTIrus.

No fitting, native approximation, installation or retained render audio.
"""
import argparse
from pathlib import Path
import json

import numpy as np
from dsp_lab.provenance import sha256, write_json
from dsp_lab.waveform import compare

import preset_control_semantics as controls


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--reference',type=Path,required=True)
    parser.add_argument('--firmware',type=Path,required=True)
    parser.add_argument('--calibration',type=Path,required=True)
    parser.add_argument('--output',type=Path,required=True)
    args=parser.parse_args();args.mode='static-fx'
    args.reference=args.reference.resolve();args.firmware=args.firmware.resolve()
    args.output=args.output.resolve();args.output.mkdir(parents=True,exist_ok=False)
    calibration=json.loads(args.calibration.read_text())
    assert calibration['passed'] and calibration['reference_binary_sha256']==sha256(args.reference)
    assert calibration['firmware_sha256']==sha256(args.firmware)
    receipt=dict(question='Do fixed TI2 Character profiles1/2/4/5/6 consume Amount or Tune?',
        reference_sha256=sha256(args.reference),firmware_sha256=sha256(args.firmware),
        calibration_sha256=sha256(args.calibration),recipe_sha256=sha256(Path(__file__)),
        sample_rate=controls.RATE,block_frames=controls.BLOCK,frames=controls.FRAMES,
        shapes=[0,127],profiles=[1,2,4,5,6],amount_tune_pairs=[[0,0],[64,64],[127,127]],
        gates='Exact initial/final512 controls,2MMU0fault,finite non-silent output. Bit-identical complete audio across Amount/Tune conditions; every fixed profile differs from dry in steady region.',
        scope='Authored original controls only; no native sound-equivalence claim.',status='running',rows=[])
    write_json(args.output/'receipt.json',receipt)
    try:
        for shape in receipt['shapes']:
            _,dry=controls.capture(args,f'fixed-shape{shape}-dry',
                                   {17:shape,282:0,225:0,226:0},100,final_readback=True)
            for kind in receipt['profiles']:
                baseline=None
                for amount,tune in receipt['amount_tune_pairs']:
                    identity=f'fixed-shape{shape}-type{kind}-amount{amount}-tune{tune}'
                    row,audio=controls.capture(args,identity,{17:shape,282:kind,225:amount,226:tune},
                                               100,final_readback=True)
                    if baseline is None:baseline=audio
                    row['complete_pcm_exact_to_amount0_tune0']=bool(np.array_equal(baseline,audio))
                    row['steady_differs_from_dry']=not np.array_equal(
                        dry[slice(*controls.WINDOW)],audio[slice(*controls.WINDOW)])
                    row['steady_versus_dry']=compare(dry[slice(*controls.WINDOW)],
                                                    audio[slice(*controls.WINDOW)],controls.RATE)
                    receipt['rows'].append(row)
                    write_json(args.output/'receipt.json',receipt)
                    assert row['complete_pcm_exact_to_amount0_tune0'],identity
                    assert row['steady_differs_from_dry'],identity
                    print(identity,'pass',flush=True)
        receipt['status']='pass'
    except Exception as error:
        receipt.update(status='failed',error=repr(error));raise
    finally:write_json(args.output/'receipt.json',receipt)


if __name__=='__main__':main()
