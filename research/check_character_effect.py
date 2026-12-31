#!/usr/bin/env python3
"""Verify recovered Character playback, resources and actual skin host bindings."""
import argparse
import sys
import os
import shutil
import subprocess
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--resource',type=Path,required=True)
    p.add_argument('--sdk',type=Path,required=True)
    p.add_argument('--native-resource',type=Path,help='complete native bundle for raw selectors including authenticated Vintage3; --resource keeps the earlier component fixture')
    p.add_argument('--output',type=Path,required=True)
    p.add_argument('--ubsan',action='store_true')
    p.add_argument('--dsp-include',type=Path,help='explicit pinned DSP Lab headers for an isolated validation build')
    p.add_argument('--envelopes',type=Path,help='existing private native envelope prerequisite for the MPC skin')
    p.add_argument('--only',choices=('mpc-character','skin'),help='rerun an affected integration check')
    p.add_argument('--skin-python',type=Path,default=Path(sys.executable),help='interpreter with Pillow for skin checks')
    a=p.parse_args();root=Path(__file__).resolve().parents[1]
    if a.only!='skin' and not a.envelopes:p.error('--envelopes is required by the native MPC skin')
    if a.output.exists():raise ValueError('Use a fresh scalar receipt')
    report=dict(scope='Native Character floating-bus integration, exact independent word-processor agreement, Engine audibility, resource loading, real MPC host parameter aliases and skin visibility. No full-preset/hardware parity claim',
                resource_sha256=sha256(a.resource),native_resource_sha256=sha256(a.native_resource or a.resource),ubsan=a.ubsan,runs=[],
                envelopes_sha256=sha256(a.envelopes) if a.envelopes else None,
                skin_sources_sha256={str(p.relative_to(root)):sha256(p) for p in (
                    root/'mpc-skin/tests/mpc_skin_test.py',root/'mpc-skin/scripts/mpc_effects.py',
                    root/'mpc/Virion/skins/TUI.json',root/'mpc/Virion/parameters.json',
                    root/'mpc/Virion/src/Parameters.hpp',root/'mpc/Virion/skin-layout.json')},
                sources_sha256={str(q.relative_to(root)):sha256(q) for q in (
                    *sorted((root/'include/virion').glob('*character*.hpp')),
                    root/'include/virion/effects.hpp',root/'include/virion/engine.hpp',
                    root/'mpc/Virion/src/Virion.cpp',root/'desktop/DesktopContent.hpp',
                    root/'tests/ti2_character_effect_test.cpp',root/'tests/ti2_character_effect_fixture.hpp',
                    root/'tests/mpc_character_skin_test.cpp',root/'tests/desktop_character_content_test.cpp')})
    def run(name,argv,env=None):
        r=subprocess.run(list(map(str,argv)),cwd=root,env=env,capture_output=True,text=True,timeout=240)
        report['runs'].append(dict(name=name,command=list(map(str,argv)),exit=r.returncode,stdout=r.stdout,stderr=r.stderr))
        print(name,r.returncode,flush=True)
        if r.returncode:raise RuntimeError(name+': '+r.stderr+r.stdout)
    try:
        with audio_workspace() as scratch:
            content=scratch/'Content';content.mkdir()
            presets=content/'Presets';presets.mkdir()
            for bank in (root/'presets/ti-edm').glob('*.mid'):
                shutil.copyfile(bank,presets/bank.name)
            shutil.copyfile(a.native_resource or a.resource,content/'ti2-character.bin')
            if a.envelopes:shutil.copyfile(a.envelopes,content/'ti2-envelope.tables')
            flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(a.dsp_include or get_include()),
                   '-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
            flags+=['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'] if a.ubsan else ['-O2']
            names=['ti2_character_effect','ti2_character_runtime','effects','effect_bypass','patch_update','engine',
                   'desktop_character_content','mpc_character_skin']
            if a.only=='mpc-character':names=['mpc_character_skin']
            if a.only=='skin':names=[]
            for name in names:
                binary=scratch/name;source=root/'tests'/(name+'_test.cpp')
                extra=['-I'+str(a.sdk/'framework')] if name=='mpc_character_skin' else []
                run(name+'-build',['c++',*flags,*extra,source,root/'tests/allocation_probe.cpp','-o',binary])
                args=[a.resource.resolve()] if name=='ti2_character_effect' else [content] if name=='desktop_character_content' else []
                env=dict(os.environ,MPC_PLUGIN_FOLDER=str(scratch))
                run(name+'-test',[binary,*args],env)
                binary.unlink()
            # No generated skins are rewritten by this check.
            if not a.ubsan and a.only!='mpc-character':
                run('skin-visibility',[a.skin_python,root/'mpc-skin/tests/mpc_skin_test.py','--sdk',a.sdk,'--native-tabs',
                    'MpcSkinTests.test_native_tab_character_effect_bindings',
                    'MpcSkinTests.test_all_fx_bypass_buttons_bind_persistent_native_controls'])
    finally:
        report['scratch_removed']=not scratch.exists()
        a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)


if __name__=='__main__':main()
