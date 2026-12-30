#!/usr/bin/env python3
"""Extract the TI2 fixed Character graph/control recipe from owned firmware.

Output contains private firmware-derived words and must remain local/ignored.
This recovers topology and coefficient-generator inputs, not a sound processor.
"""
import argparse
import json
from pathlib import Path

from dsp_lab.firmware import sign_extend
from dsp_lab.provenance import sha256, write_json
from extract_effect_presets import extract, VARIANTS


# Descriptor addresses identify the original TI2 node vocabulary. Arity is
# independently checked against each node's initializer in the loader image.
NODES={
    0x5aaa7:('curve_coordinate',6),
    0x595b7:('biquad_coefficients',4),
    0x594a2:('first_order_coefficients',3),
    0x5971f:('scaled_biquad',2),
    0x5969b:('biquad',2),
    0x5951f:('first_order',2),
    0x5af59:('gain',3),
}
FIXED=(1,2,4,5,6)
EXPECTED={
    1:('scaled_biquad','biquad'),
    2:('scaled_biquad','first_order'),
    4:('scaled_biquad',)*3,
    5:('scaled_biquad','scaled_biquad','first_order'),
    6:('scaled_biquad',)*3,
}
FINISH=0x457dc4


def require(condition,message):
    if not condition:raise ValueError(message)


def recover(memory):
    external=memory['EXTERNAL']
    def word(address):
        try:return external[address]
        except KeyError as error:raise ValueError('Incomplete TI2 Character image') from error
    require(word(0x57c74)==8,'Unexpected Character selector count')
    require(word(0x47b51+2*282+1)==0x57cc3,'Unexpected Character receiver')
    require(word(0x57cc7)==0x566a6,'Unexpected Character receiver destination')
    selectors=[word(0x57c75+i) for i in range(9)]
    profiles=[]
    for selector in FIXED:
        wrapper=selectors[selector]
        require([word(wrapper+i) for i in (0,1,2,4,5)]==
                [0x61f400,4,0x62f400,0x0af080,0x57da5],
                'Unexpected Character template registration')
        start=word(wrapper+3)
        ports=[word(start+i) for i in range(4)]
        require(ports==[0x980000|start,0x980000|(start+1),
                        0xa80000|(start+2),0xa80000|(start+3)],
                'Unexpected Character stereo ports')
        cursor=start+4;nodes=[];static={}
        while word(cursor)!=FINISH:
            descriptor=word(cursor)
            require(descriptor in NODES,'Unknown Character node at '+hex(cursor))
            name,arity=NODES[descriptor]
            args=[word(cursor+1+i) for i in range(arity)]
            require(not any(a in (0x566a7,0x566a8) for a in args),
                    'Fixed Character template unexpectedly reads Amount/Tune')
            if name=='curve_coordinate':inputs=args[1:4]
            elif name=='biquad_coefficients':inputs=args[:1]
            elif name=='first_order_coefficients':inputs=args[:2]
            elif name=='gain':inputs=args[:1]
            else:inputs=[]
            for source in inputs:
                static[str(source)]=dict(address=source,word=word(source),
                                         signed_word=sign_extend(word(source),24))
            nodes.append(dict(address=cursor,descriptor=descriptor,kind=name,args=args))
            cursor+=arity+1
            require(cursor-start<128,'Unterminated Character template')
        audio=[n for n in nodes if n['kind'] in ('scaled_biquad','biquad','first_order','gain')]
        require(len(audio)%2==0,'Unpaired Character stereo node')
        stages=[]
        for left,right in zip(audio[::2],audio[1::2]):
            require(left['kind']==right['kind'],'Asymmetric Character stereo kernels')
            stages.append(dict(kind=left['kind'],left=left['args'],right=right['args']))
        kinds=tuple(s['kind'] for s in stages)
        require(kinds==EXPECTED[selector]+(('gain',) if selector==6 else ()),
                'Unexpected fixed Character topology')
        profiles.append(dict(selector=selector,name=VARIANTS['character'][3][selector],
            wrapper_address=wrapper,body_address=start,ports=ports,nodes=nodes,
            stages=stages,static_control_words=sorted(static.values(),key=lambda x:x['address']),
            consumes_amount=False,consumes_tune=False))
    return dict(schema='virion-ti2-fixed-character-recipe-v1',parameter=282,
                profiles=profiles,scope='Recovered fixed-profile topology and original coefficient inputs; runtime/coefficient arithmetic and sample-rate qualification remain separate')


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('firmware',type=Path)
    parser.add_argument('--output',type=Path,required=True)
    args=parser.parse_args()
    require(not args.output.exists(),'Output must be a fresh private file')
    _,_,memory,provenance=extract(args.firmware.read_bytes())
    recipe=recover(memory)
    recipe.update(provenance,extractor_sha256=sha256(Path(__file__)))
    args.output.parent.mkdir(parents=True,exist_ok=True)
    write_json(args.output,recipe)
    print(json.dumps(dict(profiles=len(recipe['profiles']),
                         stereo_processing_stages=sum(len(p['stages']) for p in recipe['profiles']),
                         output_sha256=sha256(args.output))))


if __name__=='__main__':main()
