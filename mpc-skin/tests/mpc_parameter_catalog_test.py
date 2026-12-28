"""Check the actual VST index permutation, not optional display hints."""
import json
from pathlib import Path
import sys
import unittest

ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'mpc-skin/scripts'))
from mpc_parameter_catalog import catalog, section, SECTIONS


class ParameterCatalogTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.parameters=json.loads((ROOT/'mpc/Virion/parameters.json').read_text())
        cls.names=catalog(cls.parameters)

    def test_names_are_unique_bounded_and_visible(self):
        self.assertEqual(len(self.names),len({name.casefold() for name in self.names}))
        for name in self.names:
            self.assertLessEqual(len(name.encode('utf-8')),31)
            self.assertEqual(name,name.strip())
            self.assertIn(' / ',name)
            self.assertTrue(all(ord(c)>=32 and ord(c)!=127 for c in name))

    def test_soft_knobs_are_explicit_without_patch_names(self):
        byid={p['id']:self.names[i] for i,p in enumerate(self.parameters)}
        for knob in range(3):
            self.assertEqual(byid[f'ui.qlink.{8+knob}'],f'Main / Soft Knob {knob+1}')

    def test_every_section_has_its_intended_prefix(self):
        examples={'gain':'Main','classic0.shape':'Osc 1','wavetable1.position':'Osc 2',
                  'oscillator3Level':'Osc 3','fmAmount':'Osc Mix','cutoffHz':'Filters',
                  'amplitude.attack':'Envelopes','lfo0.rateHz':'LFO 1',
                  'tiModulation.slot0.amount0':'Modulation','arpeggiator.mode':'Arpeggiator',
                  'effects.delayMix':'Effects','keyMode':'Settings','browser.previous':'Presets'}
        byid={p['id']:self.names[i] for i,p in enumerate(self.parameters)}
        for identity,prefix in examples.items():
            self.assertTrue(byid[identity].startswith(prefix+' / '),identity)

    def test_real_project_profile_rewrites_all_numeric_bindings(self):
        sdk=Path(__import__('os').environ['MPC_PLUGIN_SDK'])
        sys.path.insert(0,str(sdk/'tools'))
        import gen_ui as ui
        import mpc_host_parameters as host
        def read(path):return json.loads(path.read_text(),object_pairs_hook=ui.Obj)
        tui=read(ROOT/'mpc/Virion/skins/TUI.json');links=read(ROOT/'mpc/Virion/skins/Q-Links.json')
        projected,mapping=host.project(ui,tui,links,self.parameters)
        self.assertEqual(len(mapping),len(set(mapping)))
        self.assertTrue(all(index>=0 for index in mapping))
        self.assertLessEqual(len(mapping),4096)
        displayed=[self.names[index] for index in mapping]
        # Derive expected order from the strings a host actually receives.
        expected=sorted(displayed,key=lambda name:(SECTIONS.index(name.split(' / ',1)[0]),name.casefold()))
        self.assertEqual(displayed,expected)
        self.assertEqual(displayed[0],'Main / Attack')
        self.assertNotEqual(mapping[0],0)
        for handle in host.bindings(projected):self.assertLess(handle,len(mapping))
        maps=[dict(links)['Program Mode Q-Links']]
        maps += [dict(row)['Q-Links'] for row in dict(dict(links)['Screen Mode Q-Links'])['map']]
        for row in maps:
            for _,index in row:
                self.assertTrue(index==-1 or 0<=index<len(mapping))


if __name__=='__main__':unittest.main()
