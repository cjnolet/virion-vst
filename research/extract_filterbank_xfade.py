#!/usr/bin/env python3
"""Recover the private original TI2 XFade graph and original-helper plan.

Descriptors are parsed by initializer arity, never executed as DSP. All private
descriptor arguments/table data remain in the caller's output directory.
"""
import argparse
import json
import struct
from pathlib import Path
from dsp_lab.provenance import sha256, write_json
from extract_effect_presets import extract, require

NODES={0x5b8a5:('copy',2),0x5b93e:('add',3),0x5b812:('resonance',4),
       0x5b96f:('subtract',3),0x5ab49:('slope',4),0x5ba46:('shape_table',3),
       0x5aba4:('low_weight',4),0x5abd4:('band_weight',4),
       0x5bb8f:('high_low_weights',5),0x595b7:('denominator',4),
       0x5966e:('numerator',3),0x5969b:('audio',2)}
WRAPPERS=(0x5793d,0x5798f,0x579db,0x57a2d)
SECTIONS=(1,1,2,3)
FIRMWARE_SHA256='8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a'

def control_tables(memory):
    external=memory['EXTERNAL'];x=memory['X']
    require(external.get(0x5ba46)==0x5ba4c and external.get(0x5aba4)==0x5abaa and
            external.get(0x5abd4)==0x5abda and external.get(0x5bb8f)==0x5bb95,
            'Unexpected XFade control helper anchors')
    for base in (0x5d786,0x5d78a,0x5d78e):require(external.get(base)==2,'Unexpected One-pole shape table length')
    words=[x[0x1e71],x[0x1f04],x[0x1f16],external[0x5d773],
           external[0x5ab3b],external[0x5ab3b],external[0x5ab3c],external[0x5ab3d],external[0x5d772]]
    words.extend(external[0x5a73f+i] for i in range(65))
    words.extend(external[0x5bb36+i] for i in range(34))
    for row in range(3):words.extend(external[0x5d787+row*4+i] for i in range(3))
    require(len(words)==117,'Incorrect XFade control table payload')
    return struct.pack('<8I',0x54434656,1,117,65,34,3,3,0)+b''.join(w.to_bytes(3,'little') for w in words)

def recover(memory):
    data=memory['EXTERNAL']
    def word(at):
        require(at in data,'Incomplete XFade image at '+hex(at))
        return data[at]
    require(word(0x576df)==11,'Unexpected Filter Bank selector count')
    require(tuple(word(0x576e0+s) for s in range(5,9))==WRAPPERS,
            'Unexpected XFade selector table')
    for raw,receiver in enumerate((0x576ec,0x576f7,0x57702,0x57707,0x5770c,0x57717,0x57722)):
        require(word(0x47b51+2*(275+raw)+1)==receiver,'Unexpected XFade receiver')
    profiles=[]
    for selector,wrapper,sections in zip(range(5,9),WRAPPERS,SECTIONS):
        require([word(wrapper+i) for i in (0,1,2,4,5)]==
                [0x61f400,4,0x62f400,0x0af080,0x57da5],
                'Unexpected XFade registration')
        start=word(wrapper+3)
        require([word(start+i) for i in range(4)]==
                [0x980000|start,0x980000|(start+1),0xa80000|(start+2),0xa80000|(start+3)],
                'Unexpected XFade ports')
        cursor=start+4;nodes=[]
        while word(cursor)!=0x457dc4:
            descriptor=word(cursor)
            require(descriptor in NODES,'Unknown XFade node at '+hex(cursor))
            kind,count=NODES[descriptor]
            args=[word(cursor+1+i) for i in range(count)]
            require(0x56699 not in args and 0x5669d not in args,'Unexpected Mix/ShapeRight dependency')
            # The descriptor's initializer consumes count template arguments.
            # Runtime plan arguments differ for shape_table (initializer swaps).
            nodes.append(dict(address=cursor,descriptor=descriptor,kind=kind,args=args))
            cursor+=count+1
            require(cursor-start<128,'Unterminated XFade graph')
        audio=[n for n in nodes if n['kind']=='audio']
        require(len(audio)==sections*2,'Unexpected XFade audio section count')
        require([n['kind'] for n in nodes[-(sections*2+2):]][:2]==['denominator','numerator'],
                'Unexpected XFade coefficient/audio ordering')
        ports=[(0x980000|start,0xa80000|(start+2)),
               (0x980000|(start+1),0xa80000|(start+3))]
        for channel in range(2):
            chain=[n['args'] for n in audio if n['args']==list(ports[channel])]
            require(len(chain)==sections,'Unexpected XFade cascade ports')
        profiles.append(dict(selector=selector,wrapper=wrapper,body=start,
                             sections_per_channel=sections,nodes=nodes,
                             mix_consumed=False,shape_right_consumed=False))
    return dict(schema='virion-ti2-xfade-recipe-v1',profiles=profiles,
                scope='Original template topology and helper plan; execution/lifecycle qualification is separate')

def plan(profile):
    bindings={};next_word=0x73000;lines=[]
    def resolve(pointer):
        nonlocal next_word
        if pointer<0x800000:return pointer
        identity=pointer&0x7ffff
        if identity not in bindings:bindings[identity]=next_word;next_word+=1
        return bindings[identity]
    for node in profile['nodes']:
        args=node['args'];kind=node['kind']
        if kind=='audio':continue
        if kind=='shape_table':args=[args[1],args[0],args[2]]
        args=[resolve(a) for a in args]
        lines.append(f'{node["descriptor"]:x} '+' '.join(f'{a:x}' for a in args))
    return '\n'.join(lines)+'\n'

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('firmware',type=Path)
    parser.add_argument('--output',required=True,type=Path)
    args=parser.parse_args();require(not args.output.exists(),'Output must be fresh/private')
    require(sha256(args.firmware)==FIRMWARE_SHA256,'Unrecognized original TI2 firmware hash')
    _,_,memory,provenance=extract(args.firmware.read_bytes());recipe=recover(memory)
    recipe.update(provenance,extractor_sha256=sha256(Path(__file__)))
    args.output.mkdir(parents=True)
    write_json(args.output/'recipe.json',recipe)
    resource=args.output/'control-tables.bin';resource.write_bytes(control_tables(memory))
    write_json(args.output/'control-tables.json',dict(provenance,resource_sha256=sha256(resource),
               resource_bytes=resource.stat().st_size,extractor_sha256=sha256(Path(__file__)),
               scope='Original generic XFade lookup tables, not captured coefficient contexts'))
    for profile in recipe['profiles']:(args.output/f'selector{profile["selector"]}.plan').write_text(plan(profile))
    print(json.dumps(dict(profiles=4,sections_per_channel=SECTIONS,recipe_sha256=sha256(args.output/'recipe.json'))))

if __name__=='__main__':main()
