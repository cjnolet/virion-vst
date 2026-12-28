"""Check the actual VST index permutation, not optional display hints."""
import json
from pathlib import Path
import sys
import unittest

ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'mpc-skin/scripts'))
from mpc_parameter_catalog import GROUPS, group, host_name


class ParameterCatalogTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.parameters=json.loads((ROOT/'mpc/Virion/parameters.json').read_text())
        cls.by_id={parameter['id']:parameter for parameter in cls.parameters}

    def test_soft_knobs_are_explicit_without_patch_names(self):
        for knob in range(3):
            parameter=self.by_id[f'ui.qlink.{8+knob}']
            self.assertEqual(host_name(parameter),f'Soft Knob {knob+1}')
            self.assertEqual(group(parameter),'Main')

    def test_every_section_has_its_intended_prefix(self):
        examples={'classic0.shape':'Osc 1','wavetable1.position':'Osc 2',
                  'oscillator3Level':'Osc Mixer','fmAmount':'Osc FM','cutoffHz':'Filter 1',
                  'amplitude.attack':'Env Amp','lfo0.rateHz':'LFO 1',
                  'arpeggiator.mode':'Arp','effects.delayMix':'FX Delay'}
        for identity,prefix in examples.items():
            parameter=self.by_id[identity]
            self.assertTrue(host_name(parameter).startswith(prefix+' '),identity)
            self.assertEqual(group(parameter),prefix.split()[0])
        for identity,category in {'gain':'Main','tiModulation.slot0.amount0':'Matrix',
                                  'keyMode':'Settings','browser.previous':'Presets'}.items():
            self.assertEqual(group(self.by_id[identity]),category)

    def test_real_project_profile_rewrites_all_numeric_bindings(self):
        sdk=Path(__import__('os').environ['MPC_PLUGIN_SDK'])
        sys.path.insert(0,str(sdk/'tools'))
        import gen_ui as ui
        import mpc_host_parameters as host
        def read(path):return json.loads(path.read_text(),object_pairs_hook=ui.Obj)
        tui=read(ROOT/'mpc/Virion/skins/TUI.json');links=read(ROOT/'mpc/Virion/skins/Q-Links.json')
        projected,mapping=host.project(ui,tui,links,self.parameters,grouped=True)
        self.assertEqual(len(mapping),len(set(mapping)))
        self.assertTrue(all(index>=0 for index in mapping))
        self.assertLessEqual(len(mapping),4096)
        sections=[GROUPS.index(group(self.parameters[index])) for index in mapping]
        self.assertEqual(sections,sorted(sections))
        self.assertEqual(mapping[0],0)
        for section in set(sections):
            names=[host_name(self.parameters[index]).casefold() for index, item in zip(mapping,sections)
                   if item==section and index!=0]
            self.assertEqual(names,sorted(names))
        self.assertFalse(any(self.parameters[index].get('retired') or
                             self.parameters[index].get('hostHidden') for index in mapping))
        for handle in host.bindings(projected):self.assertLess(handle,len(mapping))
        maps=[dict(links)['Program Mode Q-Links']]
        maps += [dict(row)['Q-Links'] for row in dict(dict(links)['Screen Mode Q-Links'])['map']]
        for row in maps:
            for _,index in row:
                self.assertTrue(index==-1 or 0<=index<len(mapping))


if __name__=='__main__':unittest.main()
