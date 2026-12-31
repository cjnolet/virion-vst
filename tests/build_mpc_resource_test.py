"""Verify required resources in Virion builds and release archives."""
import contextlib
import importlib.util
import io
import json
from pathlib import Path
import sys
import unittest
from unittest import mock
from zipfile import ZipFile

from dsp_lab.workspace import audio_workspace

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))
sys.path.insert(0,str(ROOT/'mpc-skin/scripts'))
spec=importlib.util.spec_from_file_location('virion_build_resource_preflight',ROOT/'scripts/build_mpc.py')
build=importlib.util.module_from_spec(spec);spec.loader.exec_module(build)


class ResourcePreflightTests(unittest.TestCase):
    def test_compact_host_diagnostics_require_exact_chunk_and_one_known_transient(self):
        reset='FAIL  param 3 "Soft Knob 1": saved 0.32623 but after effSetChunk it is 0.00000 ("0")'
        search='FAIL  param 1783 "Soft Knob Destination Search": saved 0.32623 but after effSetChunk it is 0.83280 ("Search destinations...")'
        mismatch='FAIL  state round-trip: 1 parameter(s) did not come back from the saved chunk'
        exact='PASS  state round-trip: re-saved chunk is byte-identical'
        for report,expected in [
                ([reset,mismatch,exact],'a Soft Knob’s transient controller position'),
                ([search,mismatch,exact],'the discarded search draft'),
                ([search,mismatch],None),
                ([search,reset,mismatch,exact],None),
                ([search.replace('Search destinations...','lead'),mismatch,exact],None),
                ([search.replace('Soft Knob Destination Search','Filter 1 Cutoff'),mismatch,exact],None)]:
            with self.subTest(report=report):
                self.assertEqual(build.compact_host_transient_reset('\n'.join(report)),expected)

    def test_finished_archive_contains_slider_images(self):
        images={'thumbImage':'preset-scroll-thumb.png','revealedImage':''}
        # The SDK walker supplies the path of each field to the reference scan.
        def walk(tui):
            return (('/componentData/data/'+key,value) for key,value in tui.items())

        with audio_workspace() as tmp:
            archive=tmp/'virion-mpc.zip'
            prefix='Virion/Plugin Skins/'
            with ZipFile(archive,'w') as package:
                package.writestr(prefix+'TUI.json',json.dumps(images))
            with self.assertRaisesRegex(ValueError,'missing native skin images: preset-scroll-thumb.png'):
                build.verify_packaged_skin(archive,'Virion',walk)
            with ZipFile(archive,'a') as package:
                package.writestr(prefix+'preset-scroll-thumb.png',b'test asset')
            build.verify_packaged_skin(archive,'Virion',walk)

    def scenario(self,*,retained=None,fallback=None,explicit=None,legacy=False):
        with audio_workspace() as tmp:
            root=tmp/'source';project=root/'mpc/Virion';content=project/'Content';content.mkdir(parents=True)
            sdk=tmp/'sdk';(sdk/'framework').mkdir(parents=True);(sdk/'framework/mpc_plugin.h').touch()
            destination=content/'ti2-filter.tables'
            if retained is not None:destination.write_text(retained)
            if fallback is not None:
                path=root/'private/filter-integration/ti2-filter-v2.tables';path.parent.mkdir(parents=True);path.write_text(fallback)
            args=['build_mpc.py','--sdk',str(sdk),'--target','all','--package']
            if explicit is not None:
                path=tmp/'explicit.tables';path.write_text(explicit);args+=['--ti2-filters',str(path)]
            if legacy:args+=['--allow-legacy-filter-tables']
            error=io.StringIO()
            with mock.patch.object(build,'ROOT',root),mock.patch.object(build,'PROJECT',project),mock.patch.object(sys,'argv',args),\
                 mock.patch.object(build.shutil,'which',return_value=None),contextlib.redirect_stderr(error):
                # Deliberately stop after resource preflight, before any build.
                with self.assertRaises(SystemExit) as stopped:build.main()
                self.assertEqual(stopped.exception.code,2)
            return (destination.read_text() if destination.exists() else None),error.getvalue()

    def test_retained_complete_tables_survive_legacy_fallback(self):
        current='VirionFilterTables 8\nretained fixture\n'
        result,error=self.scenario(retained=current,fallback='VirionFilterTables 4\nlegacy fixture\n')
        self.assertEqual(result,current)
        self.assertIn('a C++17 compiler is required',error)
        self.assertNotIn('Full TI2 saturation support requires',error)

    def test_explicit_complete_tables_take_precedence(self):
        current='VirionFilterTables 8\nexplicit fixture\n'
        result,error=self.scenario(retained='VirionFilterTables 3\n',fallback='VirionFilterTables 4\n',explicit=current)
        self.assertEqual(result,current)
        self.assertIn('a C++17 compiler is required',error)

    def test_incomplete_and_missing_release_resources_are_rejected(self):
        for header in (None,'VirionFilterTables 3\n','VirionFilterTables 4\n','VirionFilterTables 7\n','Invalid 8\n'):
            with self.subTest(header=header):
                _,error=self.scenario(retained=header)
                self.assertIn('Full TI2 saturation support requires VirionFilterTables 8',error)

    def test_legacy_package_requires_explicit_diagnostic_opt_in(self):
        result,error=self.scenario(fallback='VirionFilterTables 4\n',legacy=True)
        self.assertEqual(result,'VirionFilterTables 4\n')
        self.assertIn('a C++17 compiler is required',error)

    def test_room_resource_precedence(self):
        # Packaging must not silently replace a qualified runtime/clock cohort
        # with the legacy geometry-only local fallback.
        for retained,explicit,expected in [('retained-v3',None,'retained-v3'),
                                          ('retained-v3','explicit-v3','explicit-v3'),
                                          (None,None,'legacy-v1')]:
            with self.subTest(retained=retained,explicit=explicit),audio_workspace() as tmp:
                root=tmp/'source';project=root/'mpc/Virion';content=project/'Content';content.mkdir(parents=True)
                sdk=tmp/'sdk';(sdk/'framework').mkdir(parents=True);(sdk/'framework/mpc_plugin.h').touch()
                destination=content/'ti2-effect-presets.tables'
                if retained:destination.write_text(retained)
                fallback=root/'private/ti2-effect-presets/extracted/ti2-effect-presets.tables'
                fallback.parent.mkdir(parents=True);fallback.write_text('legacy-v1')
                args=['build_mpc.py','--sdk',str(sdk),'--target','native']
                if explicit:
                    source=tmp/'explicit-effects.tables';source.write_text(explicit);args+=['--ti2-effects',str(source)]
                error=io.StringIO()
                with mock.patch.object(build,'ROOT',root),mock.patch.object(build,'PROJECT',project),mock.patch.object(sys,'argv',args),\
                     mock.patch.object(build.shutil,'which',return_value=None),contextlib.redirect_stderr(error):
                    with self.assertRaises(SystemExit):build.main()
                self.assertIn('a C++17 compiler is required',error.getvalue())
                self.assertEqual(destination.read_text(),expected)


if __name__=='__main__':unittest.main()
