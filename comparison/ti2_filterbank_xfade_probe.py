#!/usr/bin/env python3
"""Qualified original whole-instrument XFade null/positive static controls."""
import argparse
import json
from pathlib import Path
from types import SimpleNamespace
import numpy as np
from dsp_lab.provenance import sha256,write_json
from dsp_lab.waveform import compare
from preset_control_semantics import capture,RATE,BLOCK,FRAMES,ENTRY,RELEASE

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--config',required=True,type=Path)
    parser.add_argument('--output',required=True,type=Path)
    args=parser.parse_args();args.output.mkdir(parents=True,exist_ok=False)
    config=json.loads(args.config.read_text());calibration_path=Path(config['calibration'])
    calibration=json.loads(calibration_path.read_text())
    reference=Path(config['reference']);firmware=Path(config['firmware'])
    assert calibration['passed'] and calibration['reference_binary_sha256']==sha256(reference)
    assert calibration['firmware_sha256']==sha256(firmware)
    protocol=dict(question='Do original XFade5..8 static Resonance/ShapeRight endpoint contrasts null while ShapeLeft changes actual audio?',
                  reference_sha256=sha256(reference),firmware_sha256=sha256(firmware),
                  calibration_sha256=sha256(calibration_path),source_sha256=sha256(Path(__file__)),
                  sample_rate=RATE,block=BLOCK,frames=FRAMES,note=65,velocity=100,note_on=ENTRY,note_off=RELEASE,
                  comparison='Complete stereo arrays, offset0, no fitting or normalization',
                  gates='Fresh calibrated original, two MMUs, zero faults, exact initial/final512 controls, finite nonsilent audio',
                  scope='Static original single-patch contrast; no native parity or general dynamic lifecycle claim',rows=[],status='running')
    adapter=SimpleNamespace(reference=reference,firmware=firmware,output=args.output,
                            mode='static-fx',require_final_readback=True)
    try:
        for selector in range(5,9):
            base={153:0,275:selector,276:0,277:45,278:0,279:0,280:0,281:32}
            _,baseline=capture(adapter,f'xfade{selector}-base',base,100)
            for name,axis,null in (('resonance',278,True),('shape-right',280,True),('shape-left',279,False)):
                _,audio=capture(adapter,f'xfade{selector}-{name}-127',base|{axis:127},100)
                exact=bool(np.array_equal(baseline,audio))
                row=dict(selector=selector,axis=axis,name=name,exact=exact,expected_exact=null,
                         passed=exact==null,metrics=compare(baseline,audio,RATE))
                protocol['rows'].append(row);write_json(args.output/'protocol.json',protocol)
                print(f'selector{selector} {name}: exact={exact} expected={null}',flush=True)
        protocol['status']='pass' if all(row['passed'] for row in protocol['rows']) else 'failed-hypothesis'
    except Exception:
        protocol['status']='failed-reference-gate';raise
    finally:write_json(args.output/'protocol.json',protocol)
    if protocol['status']!='pass':raise SystemExit(2)

if __name__=='__main__':main()
