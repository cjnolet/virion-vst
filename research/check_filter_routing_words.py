#!/usr/bin/env python3
"""Recover private raw53 source callback/profile identities from the loader."""
import argparse
from pathlib import Path
from dsp_lab.firmware import read_hex_words
from dsp_lab.provenance import sha256, write_json
from reconstruct_dsp import reconstruct

def recover(path):
    _, memory = reconstruct(read_hex_words(path.read_text(),word_bits=24))
    ext=memory['EXTERNAL']
    callbacks=[[ext[0x46ad0+4*j+i] for j in range(3)] for i in range(4)]
    assert callbacks==[[0xa92,0xaf1,0xb3a],[0xac5,0xaf1,0xb3a],
                       [0xa91,0xb2b,0xb3d],[0x50201,0x5021d,0xb40]]
    assert [ext[a] for a in (0x4ff6b,0x4ff6d,0x4ff6f)]==[0x028184,0x028984,0x0284a4]
    assert memory['P'][0xa2c]==0x0be280 and memory['P'][0xa2d]==0x0ae480
    signed=lambda v:v-0x1000000 if v&0x800000 else v
    values=[signed(ext[0x48486+i]) for i in range(9)]
    values += [signed(memory[area][address]) for start in (0xb3a,0xb3d,0xb40)
               for address in range(start,start+3) for area in ('X','Y')]
    return callbacks,values

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('command_words',type=Path);p.add_argument('report',type=Path)
    p.add_argument('--private-controls',type=Path)
    a=p.parse_args();callbacks,values=recover(a.command_words)
    if a.private_controls:a.private_controls.write_text('\n'.join(map(str,values))+'\n')
    write_json(a.report,dict(schema=1,loader_sha256=sha256(a.command_words),raw_parameter=53,
        selectors=['Serial4','Serial6','Parallel4','Split'],callbacks=callbacks,
        scope='Static original descriptor/setter/indirect-call identity; runtime checker qualifies callback words separately'))
if __name__=='__main__':main()
