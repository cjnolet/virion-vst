#!/usr/bin/env python3
"""Bounded TI2 Cabinet order question; Off/Mint are mandatory positive controls.

Predict Cabinet-on original output by filtering Cabinet-neutral original audio
with Virion's existing Cabinet. This tests a post-Distortion hypothesis without
substituting native oscillator/distortion audio or fitting gain/latency.
"""
import argparse
import ctypes
import json
from pathlib import Path
import subprocess
import sys

import numpy as np
from dsp_lab.cpp import include_flags
from dsp_lab.provenance import sha256, toolchain, write_json
from dsp_lab.waveform import compare
from dsp_lab.workspace import audio_workspace, run_case
import preset_control_semantics as controls


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--reference',type=Path,required=True)
    parser.add_argument('--firmware',type=Path,required=True)
    parser.add_argument('--calibration',type=Path,required=True)
    parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--all-selectors',action='store_true',help='predeclare all 26 selector pairs instead of the five focused controls')
    args=parser.parse_args()
    for key in ('reference','firmware','calibration','output'):
        setattr(args,key,getattr(args,key).resolve())
    args.output.mkdir(parents=True,exist_ok=False)
    args.mode='cabinet-distortion-order-all' if args.all_selectors else 'cabinet-distortion-order'
    calibration=json.loads(args.calibration.read_text())
    assert calibration['passed'] and calibration['reference_binary_sha256']==sha256(args.reference)
    assert calibration['firmware_sha256']==sha256(args.firmware)
    root=Path(__file__).resolve().parents[1]
    source=root/'comparison/cabinet_order_probe.cpp'
    plan=dict(question=__doc__,reference_sha256=sha256(args.reference),
              firmware_sha256=sha256(args.firmware),calibration_sha256=sha256(args.calibration),
              recipe_sha256=sha256(Path(__file__)),control_recipe_sha256=sha256(Path(controls.__file__)),
              native_adapter_sha256=sha256(source),native_character_sha256=sha256(root/'include/virion/extended_effects.hpp'),
              tools=toolchain(),rate=controls.RATE,block=controls.BLOCK,frames=controls.FRAMES,
              conditions=controls.conditions(args.mode),positive_controls=[0,20],
              control_gate='For BOTH Off/Mint, predicted-vs-original steady SNR >=30dB and absolute level gap <=0.1dB. Otherwise other selector order remains uninterpretable.',
              offset_frames=0,fitting='none',completed=[],predictions=[],status='running')
    write_json(args.output/'protocol.json',plan)
    try:
        with audio_workspace() as scratch:
            library=scratch/'cabinet.dylib'
            sdk=Path(subprocess.check_output(['xcrun','--show-sdk-path'],text=True).strip())
            argv=['c++','-std=c++17','-O2','-Wall','-Wextra','-Werror','-pedantic',
                  '-dynamiclib','-fPIC','-isystem',str(sdk/'usr/include/c++/v1'),
                  *include_flags(),'-I'+str(root/'include'),str(source),'-o',str(library)]
            run_case(argv,capture_output=True,text=True,timeout=120)
            plan.update(compile_argv=argv,native_binary_sha256=sha256(library))
            native=ctypes.CDLL(str(library))
            function=native.virionCabinetPrediction
            function.argtypes=[ctypes.POINTER(ctypes.c_float),ctypes.POINTER(ctypes.c_float),
                               ctypes.c_size_t,ctypes.c_double,ctypes.c_double,ctypes.c_double]
            function.restype=None
            neutral=None
            for identity,edits,velocity in controls.conditions(args.mode):
                receipt,audio=controls.capture(args,identity,edits,velocity)
                if edits[282]==0:
                    neutral=audio
                else:
                    incoming=np.ascontiguousarray(neutral,dtype=np.float32)
                    predicted=np.empty_like(incoming)
                    function(incoming.ctypes.data_as(ctypes.POINTER(ctypes.c_float)),
                             predicted.ctypes.data_as(ctypes.POINTER(ctypes.c_float)),len(incoming),
                             controls.RATE,64/127,20*50**(64/127))
                    assert np.isfinite(predicted).all()
                    actual=audio[slice(*controls.WINDOW)]
                    selected=predicted[slice(*controls.WINDOW)]
                    metrics=compare(actual,selected,controls.RATE)
                    snr=metrics['snr_db']
                    level=metrics['level_delta_db']
                    plan['predictions'].append(dict(distortion=edits[228],
                        positive_control=edits[228] in (0,20),metrics=metrics,
                        steady_snr_db=snr,steady_level_gap_db=level,
                        positive_gate_passed=bool(snr is not None and snr>=30 and abs(level)<=.1)))
                    print(identity,'prediction SNR',snr,'level',level,flush=True)
                plan['completed'].append(identity)
                write_json(args.output/'protocol.json',plan)
        plan['scratch_removed']=not scratch.exists()
        plan['positive_controls_passed']=all(r['positive_gate_passed'] for r in plan['predictions'] if r['positive_control'])
        plan['interpretation_admitted']=plan['positive_controls_passed']
        plan['status']='complete'
    except BaseException as error:
        plan.update(status='failed',error=repr(error))
        raise
    finally:
        write_json(args.output/'protocol.json',plan)


if __name__=='__main__':
    main()
