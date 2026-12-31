"""Validate the focused main-branch memory/reverb integration with its own pin."""
import json
import subprocess
import sys
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256, toolchain, write_json
from dsp_lab.workspace import audio_workspace

root=Path(sys.argv[1]).resolve()
output=Path(sys.argv[2]).resolve()
if output.exists():raise RuntimeError('Use a fresh report')
tests=['ti2_canonical_memory','ti2_classic_reverb','ti2_classic_delay',
       'ti2_word_output','ti2_canonical_startup','ti2_wave_cache_service','ti2_resource_completion']
files=[root/'include/virion/ti2_canonical_memory.hpp',root/'include/virion/ti2_classic_reverb.hpp']
files += [root/'tests'/f'{name}_test.cpp' for name in tests]
before={str(p.relative_to(root)):sha256(p) for p in files}
report={'scope':'Focused memory-span and redundant-reverb-copy integration on main; native only',
        'dependency':toolchain(),'base':subprocess.check_output(['git','rev-parse','HEAD'],cwd=root,text=True).strip(),
        'source_sha256':before,'runs':[]}
scratch=None
try:
 with audio_workspace() as scratch:
  for sanitizer in [False,True]:
   flags=['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'] if sanitizer else ['-O2']
   for name in tests:
    binary=scratch/(name+('-ubsan' if sanitizer else ''))
    commands=[('build',['c++','-std=c++17','-Wall','-Wextra','-Werror','-pedantic',
       '-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1',
       '-I'+str(root/'include'),'-I'+str(get_include()),*flags,
       root/'tests'/f'{name}_test.cpp',root/'tests/allocation_probe.cpp','-o',binary]),('run',[binary])]
    for kind,command in commands:
     result=subprocess.run(list(map(str,command)),capture_output=True,text=True,timeout=180,cwd=root)
     report['runs'].append({'test':name,'sanitizer':sanitizer,'kind':kind,'command':list(map(str,command)),
        'exit':result.returncode,'stdout':result.stdout,'stderr':result.stderr})
     print(name,sanitizer,kind,result.returncode,result.stdout.strip()[-500:],result.stderr.strip()[-500:],flush=True)
     if result.returncode or result.stderr:raise RuntimeError(name+' '+kind+' failed')
  report['source_stable']=before=={str(p.relative_to(root)):sha256(p) for p in files}
  if not report['source_stable']:raise RuntimeError('Source changed')
  report['status']='passed'
finally:
 report['scratch_removed']=scratch is None or not scratch.exists()
 write_json(output,report)
