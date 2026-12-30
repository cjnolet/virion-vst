#!/usr/bin/env python3
"""Recover private EQ/Phaser tables and authenticate omitted MAIN56388 stage."""
import argparse,struct,json
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import FIRMWARE_SHA256
from extract_lfo_word_resources import recover as lfo_resource
BASE=0x46b18
COUNT=0x279
RECEIVERS=((173,0x50998),(174,0x5099f),(212,0x50b3d),(213,0x50b64),(214,0x50b9c),(215,0x50b7e),(216,0x50b79),(217,0x50b8b),(218,0x50b95),(219,0x50982),(220,0x5097f),(221,0x50978),(222,0x5097a),(223,0x50992),(224,0x50995))
def recover(memory):
 e=memory['EXTERNAL'];p={**e,**memory['P']}
 anchors={0x5654e:0x56388,0x56388:0x5638e,0x56397:0xbf080,0x56398:0x51161,0x5639b:0xbf080,0x5639c:0x50773,0x5639f:0xbf080,0x563a0:0x509d6,0x51161:0x0a71ce,0x51162:0x93,0x51164:0x0ea101,0x51165:0x0b74cf,0x51166:0x116,0x51168:0x0ea101,0x5143e:0x000000,0x5143f:0x0a718e,0x51440:0x93,0x50773:0x0a71d0,0x5077c:0xbf080,0x5077d:0x507ae,0x509d6:0x0b74ce,0x509e1:0x014385,0x509f1:0xbf080,0x509f2:0x53b71,0x50a0b:0xd0312,0x509a6:0x240000,0x50ba0:0x240000,0x50bac:0x44f400,0x50bad:0x334,0x50baf:0xc87}
 require(all(p.get(a)==v for a,v in anchors.items()),'Unrecognized original EQ/Phaser or Vocoder-null boundary')
 for ordinal,callback in RECEIVERS:require(e[0x47b52+2*ordinal]==callback,'Unexpected EQ/Phaser receiver binding')
 require(e[0x47b52+2*167]==0x5143e,'Unexpected Vocoder Mode receiver')
 words=[e[a] for a in range(BASE,BASE+COUNT)]+[memory[name][a] for name in ('X','Y') for a in range(0xb4b,0xb4e)]
 resource=struct.pack('<8I',0x50455156,1,BASE,COUNT,6,0x56388,0x50773,0x509d6)+b''.join(v.to_bytes(3,'little') for v in words)
 recipe=dict(schema='virion-classic-eq-phaser-v1',main_site=0x5654e,descriptor=0x56388,wrapper=0x5638e,order=[dict(entry=0x51161,identity='Vocoder',scope='excluded; actual PART X93==0 or explicitly supplied actual Y116==0'),dict(entry=0x50773,identity='EQ'),dict(entry=0x509d6,identity='Phaser')],normal_eq_mid=0x507ae,eq_type_storage='Raw219 stores PART X3D but normal50773 uses literal507AE call',part_cells=[0x37,0x50],phase_cells=[0x43,0x45],descriptor_cells=[0x46,0x48],phaser_payload_words=48,allocation_entry=0x53b71,allocation_headers=2,receiver_callbacks=[dict(ordinal=o,callback=c) for o,c in RECEIVERS],scope='Original word component, context, owner and pipeline stage; complete normal streaming/host and canonical resource-directory publication remain separate integration')
 return resource,recipe

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',type=Path,required=True);p.add_argument('--parameter-descriptions',type=Path);a=p.parse_args();require(not a.output.exists(),'Use a fresh private output directory');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unknown firmware')
 _,_,memory,origin=extract(a.firmware.read_bytes());resource,recipe=recover(memory)
 if a.parameter_descriptions:
  descriptions=json.loads(a.parameter_descriptions.read_text())['parameterdescriptions'];row=next(v for v in descriptions if v.get('page')==113 and v.get('index')==39);require(row['name']=='Vocoder Mode','Unexpected Vocoder parameter identity');recipe['parameter_description_sha256']=sha256(a.parameter_descriptions);recipe['vocoder_parameter_identity']=dict(page=113,index=39,name=row['name'])
 a.output.mkdir(parents=True);(a.output/'controls.bin').write_bytes(resource);(a.output/'lfo.txt').write_text(lfo_resource(memory));write_json(a.output/'recipe.json',recipe);write_json(a.output/'provenance.json',dict(**origin,extractor_sha256=sha256(Path(__file__)),resource_sha256={name:sha256(a.output/name) for name in ('controls.bin','lfo.txt')}))
if __name__=='__main__':main()
