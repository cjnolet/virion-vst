"""Synthetic graph validation; contains no firmware/coefficient resources."""
from pathlib import Path
import sys
import unittest

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'research'))
import extract_character_profiles as character


class FixedCharacterExtraction(unittest.TestCase):
    def fixture(self):
        memory={'EXTERNAL':{0x57c74:8,0x47b51+2*282+1:0x57cc3,0x57cc7:0x566a6,
                            0x5aa8f:0x123456,0x61000:123,0x61001:456}}
        data=memory['EXTERNAL']
        for raw in range(9):data[0x57c75+raw]=0x70000+raw*256
        descriptors={name:(address,count) for address,(name,count) in character.NODES.items()}
        for raw in character.FIXED:
            wrapper=data[0x57c75+raw];start=wrapper+6
            words=[0x61f400,4,0x62f400,start,0x0af080,0x57da5,
                   0x980000|start,0x980000|(start+1),0xa80000|(start+2),0xa80000|(start+3)]
            for kind in character.EXPECTED[raw]+(('gain',) if raw==6 else ()):
                if kind in ('scaled_biquad','biquad'):
                    words += [0x5aaa7,0,0x5aa8f,0x61000,0x61001,0xa70000,0xa70001]
                    words += [0x595b7,0x61000,0x970000,0x970001,0x459627]
                if kind=='first_order':words += [0x594a2,0x61000,0x61001,0x4594c8]
                descriptor,count=descriptors[kind]
                args=[0x61000,0x61001] if count==2 else [0x61000,0x61001,0x61001]
                words += [descriptor,*args,descriptor,*args]
            words += [character.FINISH]
            data.update({wrapper+i:word for i,word in enumerate(words)})
        return memory

    def test_all_fixed_profiles(self):
        result=character.recover(self.fixture())
        self.assertEqual([p['selector'] for p in result['profiles']],list(character.FIXED))
        for p in result['profiles']:
            self.assertFalse(p['consumes_amount']);self.assertFalse(p['consumes_tune'])
            self.assertEqual(tuple(s['kind'] for s in p['stages']),
                             character.EXPECTED[p['selector']]+(('gain',) if p['selector']==6 else ()))
            self.assertTrue(p['static_control_words'])

    def test_wrong_receiver_rejected(self):
        memory=self.fixture();memory['EXTERNAL'][0x57cc7]=123
        with self.assertRaisesRegex(ValueError,'receiver destination'):character.recover(memory)

    def test_unknown_node_rejected(self):
        memory=self.fixture();memory['EXTERNAL'][0x7010a]=0xbadbad
        with self.assertRaisesRegex(ValueError,'Unknown Character node'):character.recover(memory)

    def test_amount_dependency_rejected(self):
        memory=self.fixture();memory['EXTERNAL'][0x7010c]=0x566a7
        with self.assertRaisesRegex(ValueError,'reads Amount/Tune'):character.recover(memory)

    def test_truncation_rejected(self):
        memory=self.fixture();del memory['EXTERNAL'][0x57c75]
        with self.assertRaisesRegex(ValueError,'Incomplete'):character.recover(memory)


if __name__=='__main__':unittest.main()
