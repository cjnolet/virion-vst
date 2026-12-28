"""Replay the same635 original TI2 component witnesses to retain low-color coefficients."""
import json
import subprocess
import sys
from pathlib import Path

from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace, run_case

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'private/edm-parity-round5-root'


def main():
    previous=json.loads((OUT/'noise-component-summary.json').read_text())
    build=json.loads((OUT/'noise-check-build.json').read_text())
    source=ROOT/'comparison/reference/noise_color_check.cpp'
    assert sha256(source)==build['source_sha256']
    assert all(sha256(Path(p))==h for p,h in build['libraries'].items())
    archive=ROOT.parent/'virion-phase-round6/private/ti2-functional-phase-round6/worker003/baseline/observed/program-frame65792-dsp0.hex'
    assert sha256(archive)==previous['archived_program_sha256']
    result=OUT/'noise-component-replay.json';assert not result.exists()
    report=dict(scope=__doc__,script_sha256=sha256(Path(__file__)),previous_summary_sha256=sha256(OUT/'noise-component-summary.json'))
    with audio_workspace() as work:
        try:
            executable=work/'noise-color-check'
            command=build['command'][:-1]+[str(executable)]
            with (work/'build.log').open('w') as f:run_case(command,stdout=f,stderr=subprocess.STDOUT,timeout=180,check=True)
            report.update(build_command=command,binary_sha256=sha256(executable),build_log=(work/'build.log').read_text())
            tables=json.loads((OUT/'noise-warp-inspection-mmu-enabled.json').read_text())['rows'][0]['private_watched_words']
            fixture=work/'input.words';fixture.write_text(''.join(f'{a} {k[2:]} {v:x}\n' for a,words in tables.items() for k,v in words.items()))
            expected=next(r['sha256'] for r in json.loads((OUT/'noise-component-cleanup.json').read_text())['removed'] if r['path'].endswith('/noise-check-input.words'))
            assert sha256(fixture)==expected
            records,stderr=work/'records.txt',work/'stderr.txt'
            with records.open('w') as out,stderr.open('w') as err:run_case([executable,archive,fixture],stdout=out,stderr=err,timeout=120,check=True)
            assert sha256(records)==previous['source_sha256'] and sha256(stderr)==previous['stderr_sha256']
            report.update(records_exact_replay=True,records_sha256=sha256(records),stderr_sha256=sha256(stderr))
            run_case([sys.executable,ROOT/'comparison/edm_round5_noise_component_summary.py','--records',records,'--stderr',stderr,
                      '--output','noise-component-low-coefficients.json'],timeout=120,check=True)
            report['completed']=True
        except (AssertionError,ValueError,RuntimeError,OSError,subprocess.SubprocessError) as error:
            report.update(completed=False,error=str(error),logs={p.name:p.read_text() for p in work.glob('*.log')})
    report['scratch_removed']=not work.exists();write_json(result,report)
    if not report['completed']:raise SystemExit(1)


if __name__=='__main__':main()
