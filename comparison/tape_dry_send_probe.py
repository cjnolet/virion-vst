"""Check the narrow Tape dry correction against actual original instructions."""
import argparse,io,json,subprocess,sys,tarfile
from pathlib import Path
from dsp_lab.workspace import audio_workspace,run_case
from dsp_lab.provenance import sha256,write_json,toolchain

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'research'))
from extract_effect_presets import extract

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output',type=Path,required=True)
    args=parser.parse_args();output=args.output.resolve()
    if output.exists():raise ValueError('Use a fresh receipt')
    firmware=Path('/Users/cnolet/Documents/New project 2/virion-mpc/private/ostirus/Access Virus TI.bin')
    original=firmware.parents[2]
    source=ROOT/'comparison/reference/tape_dry_send_check.cpp'
    report=dict(question=__doc__,firmware_sha256=sha256(firmware),source_sha256=sha256(source),
                header_sha256=sha256(ROOT/'include/virion/ti2_effect_send.hpp'),tools=toolchain(),
                native_header_pin='7fdcc3e4ae6e773a8223a68c13a86b2e2f5671ad',runs=[],status='running')
    assert report['firmware_sha256']=='8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a'
    scratch=None
    try:
        _,_,memory,_=extract(firmware.read_bytes())
        with audio_workspace() as scratch:
            seed=scratch/'original.words'
            with seed.open('w') as stream:
                for area,name in enumerate(('P','X','Y')):
                    for address,value in memory[name].items():stream.write(f'{area:x} {address:x} {value:x}\n')
                for address,value in memory['EXTERNAL'].items():stream.write(f'0 {address:x} {value:x}\n')
            headers=scratch/'headers';headers.mkdir()
            archive=subprocess.check_output(['git','archive',report['native_header_pin']+':src/dsp_lab/include'],cwd=ROOT.parent/'dsp-lab-thread-placement')
            with tarfile.open(fileobj=io.BytesIO(archive)) as tar:tar.extractall(headers,filter='data')
            sdk=subprocess.check_output(['xcrun','--show-sdk-path'],text=True).strip()
            cpu=original/'private/gearmulator/source/cpu/dsp56300/source';libs=original/'build/reference/dsp'
            command=['c++','-std=c++17','-O2','-Wall','-Wextra','-Werror','-pedantic','-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-I'+str(ROOT/'include'),'-I'+str(headers),'-isystem',sdk+'/usr/include/c++/v1','-isystem',str(cpu),'-isystem',str(cpu/'asmjit/src'),str(source),str(libs/'dsp56kEmu/libdsp56kEmu.a'),str(libs/'dsp56kBase/libdsp56kBase.a'),str(libs/'asmjit/libasmjit.a'),'-lpthread','-o',str(scratch/'oracle')]
            for name,argv in [('build',command),('original',[str(scratch/'oracle'),str(seed)])]:
                result=run_case(argv,capture_output=True,text=True,timeout=180,check=False)
                report['runs'].append(dict(name=name,argv=argv,exit=result.returncode,stdout=result.stdout,stderr=result.stderr))
                if result.returncode:raise RuntimeError(result.stdout+result.stderr)
                if name=='original':assert result.stdout.count('MMU based DSP memory setup successful')==1
            report['binary_sha256']=sha256(scratch/'oracle');report['status']='pass'
    finally:
        report['scratch_removed']=scratch is not None and not scratch.exists();write_json(output,report)

if __name__=='__main__':main()
