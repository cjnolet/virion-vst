"""Synthetic format/corruption tests; contains no original coefficient tables."""
from pathlib import Path
import sys
import unittest
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'research'))
import extract_character_coefficients as coefficients

class Extraction(unittest.TestCase):
    def memory(self):
        return dict(EXTERNAL={0x4f059:5,0x4f05d:7},X={0x1f04:1,0x1f10:2})
    def context(self,rate=48000):
        core=dict(rate_word=7 if rate==48000 else 5,unity=1,shape=2)
        return dict(schema='virion-ti2-character-coefficient-context-v1',sample_rate=rate,diagnostics=dict(mmu_mappings=2,emulator_faults=0),cores=[dict(core,core=0),dict(core,core=1)])
    def output(self):
        lines=[]
        for selector in coefficients.SELECTORS:
            for stage in range(coefficients.SECTIONS[selector]):
                if (selector,stage) in coefficients.CURVES:lines.append(f'NODE {selector} {stage} curve 12 4 5')
                kind='first' if (selector,stage) in ((2,1),(5,2)) else 'biquad'
                words='1 2 3' if kind=='first' else '1 2 3 4 5'
                lines.append(f'NODE {selector} {stage} {kind} 10 {words}')
        return '\n'.join(lines+['GAIN 6 123'])
    def test_original_context(self):
        for rate in (44100,48000):self.assertEqual(coefficients.context_seed(self.memory(),self.context(rate))[0],rate)
    def test_context_rate_and_mmu(self):
        for field,value in [('sample_rate',96000),('schema','wrong')]:
            c=self.context();c[field]=value
            with self.assertRaises(ValueError):coefficients.context_seed(self.memory(),c)
        c=self.context();c['diagnostics']['mmu_mappings']=1
        with self.assertRaises(ValueError):coefficients.context_seed(self.memory(),c)
        c=self.context();c['cores'][1]['core']=0
        with self.assertRaises(ValueError):coefficients.context_seed(self.memory(),c)
        c=self.context();c['cores'][1]['rate_word']=0
        with self.assertRaises(ValueError):coefficients.context_seed(self.memory(),c)
    def test_complete_original_output(self):
        binary,detail=coefficients.parse_output(self.output(),48000,7)
        self.assertEqual(len(binary),272);self.assertEqual(len(detail['profiles']),5)
    def test_missing_duplicate_and_bad_words(self):
        for text in (self.output().replace('GAIN 6 123',''),self.output()+'\nGAIN 6 2',self.output().replace('1 2 3 4 5','16777216 2 3 4 5',1),self.output().replace('NODE 1 0','NODE 127 0',1),self.output().replace('NODE 1 0 curve 12 4 5',''),self.output()+'\nNODE 1 0 curve 12 4 5',self.output().replace('GAIN 6 123','GAIN 6 16777216'),self.output()+'\nNODE',self.output().replace('NODE 1 0 curve','NODE 1 5 curve')):
            with self.assertRaises(ValueError):coefficients.parse_output(text,48000,7)
    def test_alias_resolution_plan(self):
        profiles=[]
        for selector in coefficients.SELECTORS:
            nodes=[]
            for stage in range(coefficients.SECTIONS[selector]):nodes.append(dict(kind='biquad_coefficients',args=[1,0x950001,0xa50001,0x459627]))
            if selector==6:nodes.append(dict(kind='gain',args=[0x123,2,3]))
            profiles.append(dict(selector=selector,nodes=nodes))
        lines=coefficients.plan(dict(profiles=profiles)).splitlines()
        args=lines[0].split();self.assertEqual(args[4],args[5])

if __name__=='__main__':unittest.main()
