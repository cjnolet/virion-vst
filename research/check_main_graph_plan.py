#!/usr/bin/env python3
"""Original selector/alias-port differential; component scope, no live audio."""
import argparse
from pathlib import Path
import subprocess
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace
from extract_effect_presets import extract
import extract_control_receivers as receiver
import extract_main_graph_plan as graph

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    for name in ('firmware','original-source','original-build','dsp-include','output'):ap.add_argument('--'+name,type=Path,required=True)
    a=ap.parse_args();root=Path(__file__).resolve().parents[1]
    _,_,memory,provenance=extract(a.firmware.read_bytes());rows=graph.recover(memory)
    report=dict(**provenance,scope='Original P57DFB selector instructions and independent MAIN arguments/wrapper alias ports; no full graph/audio qualification',source_sha256=sha256(root/'comparison/reference/main_graph_plan_check.cpp'))
    with audio_workspace() as scratch:
        binary=scratch/'check';seed=scratch/'seed';resource=scratch/'graph.bin';metadata=scratch/'receivers.bin'
        resource.write_bytes(graph.resource(rows));metadata.write_bytes(receiver.resource(receiver.recover(memory)))
        report['resource_sha256']=sha256(resource)
        with seed.open('w') as f:
            for index,name in enumerate(('P','X','Y')):
                for address,value in memory[name].items():f.write(f'{index:x} {address:x} {value:x}\n')
            for address,value in memory['EXTERNAL'].items():f.write(f'0 {address:x} {value:x}\n')
        cpu=a.original_source/'source/cpu/dsp56300/source';build=a.original_build
        cmd=['/usr/bin/c++','-std=c++17','-O2','-Wall','-Wextra','-Werror','-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-I'+str(root/'include'),'-I'+str(a.dsp_include),'-isystem',str(cpu),'-isystem',str(cpu/'asmjit/src'),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1',str(root/'comparison/reference/main_graph_plan_check.cpp'),str(build/'dsp/dsp56kEmu/libdsp56kEmu.a'),str(build/'dsp/dsp56kBase/libdsp56kBase.a'),str(build/'dsp/asmjit/libasmjit.a'),'-lpthread','-o',str(binary)]
        p=subprocess.run(cmd,text=True,capture_output=True);report['compile_status']=p.returncode;report['compile_diagnostics']=p.stderr[-6000:]
        if not p.returncode:
            p=subprocess.run([str(binary),str(seed),str(resource),str(metadata)],capture_output=True,text=True,timeout=60)
            report.update(status=p.returncode,stdout=p.stdout,stderr=p.stderr,mmu_mappings=p.stdout.count('MMU based DSP memory setup successful'))
        else:report['status']='compile-failure'
    report['scratch_removed']=not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
    if report['status']!=0 or report.get('mmu_mappings')!=1 or report.get('stderr'):raise RuntimeError('MAIN differential failed; see report')
    print(report['stdout'])
if __name__=='__main__':main()
