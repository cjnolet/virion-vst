#!/usr/bin/env python3
"""Build a private fixed-Character coefficient bank with the original TI2 DSP.

Uses a separately built original-instruction helper runner and read-only original
rate context. No approximation or coefficient fit is available. Generated binary
and contextual coefficient/table data must stay private and ignored.
"""
import argparse
import json
from pathlib import Path
import struct
import subprocess
from dsp_lab.provenance import sha256,write_json
from dsp_lab.workspace import audio_workspace
from extract_effect_presets import extract
from extract_character_profiles import recover

SELECTORS=(1,2,4,5,6)
SECTIONS={1:2,2:2,4:3,5:3,6:3}
CURVES={(1,0),(2,0),(4,0),(4,1),(4,2),(5,0),(5,1),(6,0),(6,1),(6,2)}


def require(ok,message):
    if not ok:raise ValueError(message)


def context_seed(memory,context):
    require(context.get('schema')=='virion-ti2-character-coefficient-context-v1','Unknown original context schema')
    rate=context.get('sample_rate');require(rate in (44100,48000),'Unsupported original rate')
    require(context.get('diagnostics',{}).get('mmu_mappings')==2 and context.get('diagnostics',{}).get('emulator_faults')==0,'Unqualified original context')
    cores=context.get('cores',[]);require(len(cores)==2 and {c.get('core') for c in cores}=={0,1},'Two distinct original DSP contexts required')
    expected_rate=memory['EXTERNAL'][0x4f059+(4 if rate==48000 else 0)]
    for core in cores:
        require(core.get('rate_word')==expected_rate,'Original rate context disagrees with firmware rate table')
        require(core.get('unity')==memory['X'][0x1f04] and core.get('shape')==memory['X'][0x1f10],'Original fixed control context differs')
    require(all(cores[0][k]==cores[1][k] for k in ('rate_word','unity','shape')),'Original DSP coefficient contexts disagree')
    return rate,cores[0]


def plan(recipe):
    lines=[];bindings={};next_word=0x72000
    def resolve(pointer):
        nonlocal next_word
        if pointer<0x800000:return pointer
        identity=pointer&0x7ffff
        if identity not in bindings:bindings[identity]=next_word;next_word+=1
        return bindings[identity]
    for profile in recipe['profiles']:
        selector=profile['selector'];stage=0
        for node in profile['nodes']:
            kind=node['kind'];a=node['args']
            if kind=='curve_coordinate':
                args=[resolve(a[1]),resolve(a[2]),resolve(a[3]),a[0],resolve(a[4]),resolve(a[5])]
                lines.append(f'curve {selector} {stage} '+' '.join(f'{v:x}' for v in args))
            elif kind=='biquad_coefficients':
                lines.append(f'biquad {selector} {stage} '+' '.join(f'{v:x}' for v in [resolve(a[0]),resolve(a[1]),resolve(a[2]),a[3]]));stage+=1
            elif kind=='first_order_coefficients':
                lines.append(f'first {selector} {stage} '+' '.join(f'{v:x}' for v in [resolve(a[0]),resolve(a[1]),a[2]]));stage+=1
            elif kind=='gain' and not any(x.startswith(f'gain {selector} ') for x in lines):
                lines.append(f'gain {selector} 0 {a[0]:x}')
        require(stage==SECTIONS[selector],'Incomplete coefficient plan')
    return '\n'.join(lines)+'\n'


def parse_output(text,rate,rate_word):
    profiles={s:dict(sections=[[0]*5 for _ in range(3)],gain=0) for s in SELECTORS};seen=set();gain_seen=set();curve_seen=set();nodes=[]
    for line in text.splitlines():
        fields=line.split()
        if not fields or fields[0] not in ('NODE','GAIN'):continue
        require(len(fields)>=3,'Incomplete original result');selector=int(fields[1]);require(selector in profiles,'Unexpected runner selector')
        if fields[0]=='GAIN':
            require(len(fields)==3 and selector==6 and selector not in gain_seen,'Unexpected gain word');gain_seen.add(selector);gain=int(fields[2]);require(0<=gain<=0xffffff,'Invalid original gain word');profiles[selector]['gain']=gain;continue
        require(len(fields)>=5,'Incomplete original node result');stage=int(fields[2]);kind=fields[3];steps=int(fields[4]);require(0<steps<=2000,'Invalid helper instruction count')
        words=[int(x) for x in fields[5:]];require(all(0<=x<=0xffffff for x in words),'Invalid original coefficient word')
        nodes.append(dict(selector=selector,stage=stage,kind=kind,steps=steps,words=words))
        if kind=='curve':
            require(len(words)==2 and (selector,stage) in CURVES and (selector,stage) not in curve_seen,'Unexpected original curve');curve_seen.add((selector,stage));continue
        require(kind in ('first','biquad') and 0<=stage<SECTIONS[selector] and (selector,stage) not in seen,'Unexpected coefficient stage')
        expected='first' if (selector,stage) in ((2,1),(5,2)) else 'biquad'
        require(kind==expected,'Original coefficient kind differs from fixed topology')
        require(len(words)==(3 if kind=='first' else 5) and any(words),'Incomplete or zero coefficient result')
        if kind=='first':words.extend([0,0])
        profiles[selector]['sections'][stage]=words;seen.add((selector,stage))
    require(len(seen)==13 and gain_seen=={6} and curve_seen==CURVES,'Original runner did not produce every fixed stage')
    header=struct.pack('<8I',0x43464856,1,rate,rate_word,5,3,5,0)
    # Each profile's gain follows its15 section words in the binary payload.
    words=[]
    for s in SELECTORS:words.extend([v for row in profiles[s]['sections'] for v in row]+[profiles[s]['gain']])
    return header+b''.join((v&0xffffff).to_bytes(3,'little') for v in words),dict(profiles=profiles,nodes=nodes)


def build(firmware,context_path,runner,output):
    require(not output.exists(),'Output must be a fresh private resource')
    _,_,memory,provenance=extract(firmware.read_bytes());recipe=recover(memory)
    context=json.loads(context_path.read_text());require(context.get('firmware_sha256')==sha256(firmware),'Context firmware hash mismatch')
    rate,core=context_seed(memory,context)
    with audio_workspace() as scratch:
        seed=scratch/'memory.words';script=scratch/'nodes.plan'
        with seed.open('w') as f:
            for area,name in [(0,'P'),(1,'X'),(2,'Y')]:
                for address,value in memory[name].items():f.write(f'{area:x} {address:x} {value:x}\n')
            for address,value in memory['EXTERNAL'].items():f.write(f'0 {address:x} {value:x}\n')
            f.write(f'2 43 {core["rate_word"]:x}\n')
        script.write_text(plan(recipe))
        result=subprocess.run([str(runner.resolve()),str(seed),str(script)],capture_output=True,text=True,check=True)
        binary,detail=parse_output(result.stdout,rate,core['rate_word'])
        require(len(binary)==272,'Unexpected bank size')
        output.parent.mkdir(parents=True,exist_ok=True);output.write_bytes(binary)
        detail.update(provenance,sample_rate=rate,original_context_sha256=sha256(context_path),runner_sha256=sha256(runner),extractor_sha256=sha256(Path(__file__)),resource_sha256=sha256(output),seed_sha256=sha256(seed),plan_sha256=sha256(script),status='original-instruction-generated-private-coefficients')
    detail.update(scratch_removed=not scratch.exists());write_json(output.with_suffix(output.suffix+'.json'),detail)
    return detail


def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('firmware',type=Path);parser.add_argument('--context',required=True,type=Path);parser.add_argument('--runner',required=True,type=Path);parser.add_argument('--output',required=True,type=Path)
    args=parser.parse_args();result=build(args.firmware,args.context,args.runner,args.output)
    print(json.dumps(dict(sample_rate=result['sample_rate'],stages=13,resource_sha256=result['resource_sha256'])))

if __name__=='__main__':main()
