"""TI2 Noise Color word-transfer stress: full-scale impulses, alternating input and extreme histories."""
import argparse
import hashlib
import json
import subprocess
from pathlib import Path

from dsp_lab.provenance import sha256,write_json
from dsp_lab.workspace import audio_workspace,run_case
from dsp_lab.cpp import get_include
from reference_diagnostics import check_reference_log

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'private/edm-parity-round5-root'


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--effective-coefficients',action='store_true')
    parser.add_argument('--native-kernel',action='store_true')
    args=parser.parse_args()
    if args.native_kernel and not args.effective_coefficients:parser.error('native kernel needs effective coefficients')
    build=json.loads((OUT/'noise-check-build.json').read_text())
    source=ROOT/'comparison/reference/noise_color_check.cpp'
    assert sha256(source)==build['source_sha256']
    assert all(sha256(Path(p))==h for p,h in build['libraries'].items())
    text=source.read_text()
    replacements={
        'for(unsigned mode=0;mode<5;++mode)':'for(unsigned mode=5;mode<10;++mode)',
        'mode==2?0x100000:0':'mode==8?0x7fffff:mode==9?0x800000:0',
        'mode==3?0x100000:0':'mode==8?0x7fffff:mode==9?0x800000:0',
        'i==0?(mode==0?0x100000:mode==4?0xf00000:0):0':'mode==7?(i%2?0x800000:0x7fffff):i==0?(mode==5?0x7fffff:mode==6?0x800000:0):0'}
    for a,b in replacements.items():assert text.count(a)==1;text=text.replace(a,b)
    if args.effective_coefficients:
        marker='        const unsigned exit=entry==0x503d0?0x4fe74:0x4fe7d;'
        assert text.count(marker)==1
        text=text.replace(marker,'''        if(entry==0x503ee){dsp.execInterpreter();dsp.execInterpreter();dsp.execInterpreter();steps+=3;}
        std::cout<<' '<<signed24(reg(Reg_Y0))<<' '<<signed24(reg(Reg_Y1));
'''+marker)
    if args.native_kernel:
        text='#include "noise_color_native_probe.hpp"\n'+text
        marker='        const unsigned exit=entry==0x503d0?0x4fe74:0x4fe7d;'
        text=text.replace(marker,'''        const int32_t nativeGain=signed24(reg(Reg_Y0)),nativeFeedback=signed24(reg(Reg_Y1));
        const bool nativeLow=entry==0x503d0;
        const int32_t priorInput=mode==8?0x7fffff:mode==9?-0x800000:0;
        virion::ti2::research::NoiseColorHistory nativeHistory{priorInput,nativeLow?signed24(reg(Reg_B1)):priorInput};
'''+marker)
        marker="        for(unsigned i=0;i<32;++i) std::cout<<' '<<signed24(memory.get(MemArea_X,0x60000+i));"
        assert text.count(marker)==1
        text=text.replace(marker,'''        for(unsigned i=0;i<32;++i) {
            const int32_t input=mode==7?(i%2?-0x800000:0x7fffff):i==0?(mode==5?0x7fffff:mode==6?-0x800000:0):0;
            const auto expected=virion::ti2::research::noiseColorWord(input,nativeGain,nativeFeedback,nativeLow,nativeHistory);
            const auto actual=signed24(memory.get(MemArea_X,0x60000+i));
            if(actual!=expected){std::cerr<<"native mismatch mode="<<mode<<" color="<<color<<" i="<<i<<"\\n";return 1;}
            std::cout<<' '<<actual;
        }''')
    archive=ROOT.parent/'virion-phase-round6/private/ti2-functional-phase-round6/worker003/baseline/observed/program-frame65792-dsp0.hex'
    assert sha256(archive)==json.loads((OUT/'noise-component-summary.json').read_text())['archived_program_sha256']
    target=OUT/('noise-word-stress-native.json' if args.native_kernel else 'noise-word-stress-effective.json' if args.effective_coefficients else 'noise-word-stress.json');assert not target.exists()
    report=dict(scope=__doc__,script_sha256=sha256(Path(__file__)),base_source_sha256=sha256(source),replacements=replacements,
                effective_preamble_coefficients=args.effective_coefficients,native_kernel=args.native_kernel,
                private_effective_color_coefficients_q23={},rows=[])
    with audio_workspace() as work:
        try:
            generated=work/'stress.cpp';generated.write_text(text);executable=work/'stress'
            command=[str(generated) if a==str(source) else a for a in build['command'][:-1]]+[str(executable)]
            if args.native_kernel:
                command[1:1]=['-I'+str(ROOT/'include'),'-I'+str(ROOT/'comparison/reference'),'-I'+str(get_include())]
                report['native_adapter_sha256']=sha256(ROOT/'comparison/reference/noise_color_native_probe.hpp')
            with (work/'build.log').open('w') as log:run_case(command,stdout=log,stderr=subprocess.STDOUT,timeout=180,check=True)
            report.update(generated_source_sha256=sha256(generated),binary_sha256=sha256(executable),command=command,build_log=(work/'build.log').read_text())
            tables=json.loads((OUT/'noise-warp-inspection-mmu-enabled.json').read_text())['rows'][0]['private_watched_words']
            fixture=work/'input.words';fixture.write_text(''.join(f'{a} {k[2:]} {v:x}\n' for a,words in tables.items() for k,v in words.items()))
            records,stderr=work/'records.txt',work/'stderr.log'
            with records.open('w') as out,stderr.open('w') as err:run_case([executable,archive,fixture],stdout=out,stderr=err,timeout=120,check=True)
            report['diagnostics']={p.name:check_reference_log(p) for p in (records,stderr)}
            assert records.read_text().count('MemoryBuffer@213: MMU based DSP memory setup successful')==1
            if args.effective_coefficients:
                reconstructed=''
                for line in records.read_text().splitlines(True):
                    w=line.split()
                    reconstructed+=(' '.join(w[:7]+w[9:])+'\n') if w and w[0].isdigit() else line
                assert hashlib.sha256(reconstructed.encode()).hexdigest()==json.loads((OUT/'noise-word-stress.json').read_text())['records_sha256']
                report['original_outputs_exactly_repeat_prior_stress']=True
            for line in records.read_text().splitlines():
                w=line.split()
                if not w or not w[0].isdigit():continue
                mode,color=map(int,w[:2]);gain,feedback,a,b=map(int,w[3:7]);low=color<64
                if args.effective_coefficients:
                    gain,feedback=map(int,w[7:9]);outputs=list(map(int,w[11:]));coefficients=[gain,feedback,b if low else 0]
                    prior=report['private_effective_color_coefficients_q23'].setdefault(str(color),coefficients);assert prior==coefficients
                else:
                    outputs=list(map(int,w[9:]));
                    if not low:gain,feedback=a,a-b
                previous_input=0x7fffff if mode==8 else -0x800000 if mode==9 else 0
                previous_output=b if low else previous_input
                errors=[]
                for i,actual in enumerate(outputs):
                    x=(0x7fffff if i%2==0 else -0x800000) if mode==7 else (0x7fffff if mode==5 else -0x800000 if mode==6 else 0) if i==0 else 0
                    expected=(gain*(x+(previous_input if low else -previous_input))+feedback*previous_output)//0x400000
                    expected=max(-0x800000,min(0x7fffff,expected));errors.append(actual-expected)
                    previous_input,previous_output=x,actual
                report['rows'].append(dict(mode=mode,color=color,low=low,samples=len(outputs),max_abs_lsb=max(map(abs,errors)),
                                          rail_words=sum(x in (-0x800000,0x7fffff) for x in outputs),
                                          first_eight=outputs[:8] if color in (0,32,63,65,96,127) else None))
            assert len(report['rows'])==635
            report.update(records_sha256=sha256(records),completed=True)
        except (AssertionError,ValueError,RuntimeError,OSError,subprocess.SubprocessError) as error:
            report.update(completed=False,error=str(error),logs={p.name:p.read_text() for p in work.glob('*.log')})
    report['scratch_removed']=not work.exists();write_json(target,report)
    if not report['completed']:raise SystemExit(1)
    print({kind:max(r['max_abs_lsb'] for r in report['rows'] if r['low']==low) for kind,low in [('low',True),('high',False)]})


if __name__=='__main__':main()
