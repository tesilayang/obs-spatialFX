"""Offline guard tests. No OBS, network, installed plugins or project configuration are modified."""
import hashlib
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import workspace_audit as guard
import guard as runner
import finish


class GuardTests(unittest.TestCase):
    def setUp(self):
        # Only tiny synthetic files in the active task. Never link to a real shared asset.
        work = ROOT / 'work' / ('v' + guard.version(ROOT)) / 'active/guard-tests'
        guard.local(ROOT, work)
        work.mkdir(parents=True, exist_ok=True)
        tmp = tempfile.TemporaryDirectory(dir=work)
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.task = self.root / 'work/v9.2.0/active/test'
        self.task.mkdir(parents=True)
        self.blob = b'fictional runtime test marker'
        self.hashes = {len(self.blob): {hashlib.sha256(self.blob).hexdigest()}}

    def test_installed_proof_must_come_from_installed_dll(self):
        import json
        root=self.root; qa=root/'installed';qa.mkdir()
        (qa/'module.json').write_text(json.dumps({'module':str(root/'build/obs-spatial-fx.dll'),'dllHash':'a'}))
        with self.assertRaisesRegex(ValueError,'Wrong installed module'):
            finish.delivery.installation_report(root,root,{'version':'1.0.0','payload':{'obs-spatial-fx.dll':'a'}},'b')

    def test_legacy_relocation_readback_includes_empty_dirs_and_bytes(self):
        root=self.root; source=root/'work/v1.2.3';target=root/'archive/versions/v1.2.3/evidence/retired-work'
        (source/'empty').mkdir(parents=True);(source/'log').write_bytes(b'a')
        old=guard.inventory(root,[source]);target.parent.mkdir(parents=True);source.rename(target)
        def measure(): return guard.inventory(root,[source],{source:target})
        self.assertEqual(old,measure());(target/'empty').rmdir();self.assertNotEqual(old,measure())
        (target/'empty').mkdir();(target/'log').write_bytes(b'b');self.assertNotEqual(old,measure())

    def scan(self):
        return guard.scan_outputs(self.root, '9.2.0', self.hashes)

    def test_normal_evidence_and_read_only(self):
        path = self.task / 'result.json'
        path.write_bytes(b'{}')
        self.assertFalse(self.scan())
        self.assertEqual(path.read_bytes(), b'{}')

    def test_case_insensitive_runtime_and_driver_names(self):
        for name in ['Obs64.EXE','Qt6Core.dll','OBS.dll','portable_mode.txt','spatial-qa-driver.dll','obs-frontend-api.dll']:
            with self.subTest(name=name):
                self.assertTrue(guard.forbidden(name, 'work'))
        self.assertFalse(guard.forbidden('spatial-qa-driver.dll', 'build'))

    def test_disguised_duplicate_remains_in_place(self):
        path = self.task / 'renamed.dat'
        path.write_bytes(self.blob)
        self.assertIn('DUPLICATE', str(self.scan()))
        self.assertEqual(path.read_bytes(), self.blob)

    def test_link_to_renamed_file(self):
        original = self.root / 'input.dat'
        original.write_bytes(b'test link')
        os.link(original, self.task/'log.txt')
        self.assertIn('HARDLINK', str(self.scan()))
        self.assertEqual(original.read_bytes(), b'test link')

    def test_reparse_points_are_not_followed(self):
        link = self.task/'fake-link'
        link.mkdir()
        real = guard.reparse
        with patch.object(guard, 'reparse', lambda path: path == link or real(path)):
            self.assertIn('REPARSE', str(self.scan()))
            with self.assertRaises(ValueError):
                guard.local(self.root,link/'outside.txt')

    def test_bad_layout_and_dist_version(self):
        (self.root/'work/misplaced.txt').touch()
        (self.root/'work/v9.2.0/active/loose.ini').touch()
        (self.root/'dist/v9.1.0').mkdir(parents=True)
        errors = str(self.scan())
        for name in ('misplaced.txt','loose.ini','v9.1.0'):
            self.assertIn(name,errors)

    def test_legacy_work_is_not_a_bypass(self):
        older=self.root/'work/v9.1.0/active/old'
        older.mkdir(parents=True)
        (older/'notes.md').touch()
        self.assertFalse(self.scan())
        (older/'renamed').write_bytes(self.blob)
        self.assertIn('DUPLICATE',str(self.scan()))

    def test_path_traversal(self):
        with self.assertRaises(ValueError):
            guard.local(self.root, self.root/'shared/../../outside')
        with self.assertRaises(ValueError):
            guard.local(self.root,self.root.parent/'outside')

    def test_dirty_driver_and_abandoned_backup(self):
        runtime=self.root/'shared/runtime/obs33'
        driver=runtime/'plugins/spatial-qa-driver'
        driver.mkdir(parents=True)
        (driver/'leftover.dat').touch()
        (runtime/'.v390-qa-originals').mkdir()
        errors=str(guard.runtime_errors(self.root,runtime))
        self.assertIn('DRIVER',errors)
        self.assertIn('RECOVERY',errors)

    def test_wrong_obs_root(self):
        with patch.dict(os.environ,OBS_ROOT=str(self.task)):
            self.assertIn('OBS_ROOT',str(guard.runtime_errors(self.root,self.root/'shared/runtime/obs33')))

    def test_strict_version(self):
        (self.root/'CMakeLists.txt').write_text('project(obs-spatial-fx VERSION 9.2.0 LANGUAGES C CXX)')
        self.assertEqual(guard.version(self.root),'9.2.0')
        (self.root/'CMakeLists.txt').write_text('project(unknown)')
        with self.assertRaises(ValueError):
            guard.version(self.root)

    def test_changed_asset_hash(self):
        f=self.root/'fixture.bin';f.write_bytes(b'changed')
        with self.assertRaises(ValueError):
            guard.verify(f,'0'*64)

    def test_report_does_not_accept_different_run(self):
        before={'status':'PASS','phase':'preflight','stage':'test','version':'9.2.0','protected':{'obs':'a'}}
        after=dict(before,phase='postflight')
        self.assertFalse(guard.compare(before,after))
        for key,value in [('version','9.1.0'),('stage','qa'),('status','FAIL'),('protected',{'obs':'b'})]:
            self.assertTrue(guard.compare(dict(before, **{key:value}),after))


    def test_ctest_both_summary_formats_but_never_skipped_tests(self):
        row=b'1/1 Test #1: sample ..... Passed   0.01 sec'
        for summary in (b'100% tests passed out of 1', b'100% tests passed, 0 tests failed out of 1'):
            self.assertEqual(finish.test_count([row,summary]),1)
            with self.assertRaises(ValueError):
                finish.test_count([b'1/1 Test #1: sample ..... Not Run',summary])

    def test_obs_exit_health_requires_log_and_no_remote_updates(self):
        finish.exit_health('Number of memory leaks: 0',{})
        for log in ('', 'Number of memory leaks: 1',
                    '[rtmp-services plugin] Successfully updated package\nNumber of memory leaks: 0'):
            with self.assertRaises(ValueError):
                finish.exit_health(log,{})

    def test_only_registered_integration_can_finish(self):
        self.assertEqual(finish.scenario({'9.2.0': {'finish':'camera','camera':'v920'}},'9.2.0'), ('camera','v920'))
        for row in ({},{'finish':'baseline','baseline':'baseline'}, {'finish':'camera','camera':'baseline'}):
            with self.assertRaises((KeyError,ValueError)):
                finish.scenario({'9.2.0':row},'9.2.0')

    def test_preserve_unproven_and_only_retire_verified_old_build(self):
        build=self.root/'build';build.mkdir()
        old=[build/('OBS_Spatial_FX_V9.1.0_Setup.'+ext) for ext in ('exe','pdb','ilk')]
        keep=[build/'OBS_Spatial_FX_V9.2.0_Setup.exe',build/'OBS_Spatial_FX_V10.0.0_Setup.exe',build/'other.ilk']
        for p in old+keep:p.write_bytes(('example '+p.name).encode())
        (self.task/'qa').mkdir()
        finish.old_build(self.root,'9.2.0',self.task)
        self.assertTrue(all(p.exists() for p in old))
        batch='finish-20261214-010101-'+'a'*32
        folder=self.root/'archive/versions/v9.1.0/evidence'/batch;folder.mkdir(parents=True)
        proof=dict(version='9.1.0',batch=batch,status='PASS',artifacts={p.name:finish.stamp(p) for p in old})
        finish.save(folder/'result.json',proof)
        original=old[1].read_bytes();old[1].write_bytes(b'different')
        finish.old_build(self.root,'9.2.0',self.task)
        self.assertTrue(all(p.exists() for p in old))
        old[1].write_bytes(original)
        archive=self.root/'releases/archive/v9.1.0/local';archive.mkdir(parents=True)
        (archive/old[0].name).write_bytes(old[0].read_bytes())
        item,=finish.old_build(self.root,'9.2.0',self.task)
        self.assertTrue(all(not p.exists() for p in old))
        self.assertTrue(all(p.exists() for p in keep))
        self.assertEqual(self.root/item['retained'][old[0].name],archive/old[0].name)
        self.assertEqual((self.root/item['retained'][old[1].name]).read_bytes(),original)

    def test_failed_tests_cannot_launch_qa_or_cleanup(self):
        with (
            patch.object(finish,'read',return_value={'9.2.0':{'finish':'smoke','smoke':'v920'}}),
            patch.object(finish,'sources',return_value='stable'),
            patch.object(finish,'supervised',side_effect=[None,ValueError('test failed')]),
            patch.object(finish,'artifacts',return_value={}), patch.object(finish,'check',return_value={}),
            patch.object(finish,'integrated') as qa,patch.object(finish,'old_build') as clean,
        ):
            with self.assertRaisesRegex(ValueError,'test failed'):
                finish.pipeline(self.root,self.task,'9.2.0',{})
            qa.assert_not_called();clean.assert_not_called()

    def test_preview_drift_never_executes(self):
        with (
            patch.object(finish,'pwsh',return_value='pwsh'),
            patch.object(finish.subprocess,'check_output',return_value=b'{"action":"PREVIEW ONLY","version":"9.2.0","scenario":"v920","inputs":{}}'),
            patch.object(finish.subprocess,'run') as execute,
        ):
            with self.assertRaisesRegex(ValueError,'preview drift'):
                finish.integrated(self.root,self.task,'9.2.0','camera','v920',{'qa_state':'changed'})
            execute.assert_not_called()

    def test_source_drift_during_tests_blocks_qa(self):
        with (
            patch.object(finish,'read',return_value={'9.2.0':{'finish':'smoke','smoke':'v920'}}),
            patch.object(finish,'sources',side_effect=['before','after']),
            patch.object(finish,'supervised',return_value=1), patch.object(finish,'artifacts',return_value={}),
            patch.object(finish,'check',return_value={'protected':{}}), patch.object(finish,'integrated') as qa,
        ):
            with self.assertRaisesRegex(ValueError,'source changed'):
                finish.pipeline(self.root,self.task,'9.2.0',{})
            qa.assert_not_called()

    def test_qa_failure_preserves_postflight_and_blocks_cleanup(self):
        with (
            patch.object(finish,'read',return_value={'9.2.0':{'finish':'smoke','smoke':'v920'}}),
            patch.object(finish,'sources',return_value='stable'),
            patch.object(finish,'supervised',return_value=1),patch.object(finish,'artifacts',return_value={}),
            patch.object(finish,'check',return_value={'protected':{}}) as verify,
            patch.object(finish,'integrated',side_effect=ValueError('failed QA')),patch.object(finish,'old_build') as clean,
        ):
            with self.assertRaisesRegex(ValueError,'failed QA'):
                finish.pipeline(self.root,self.task,'9.2.0',{})
            verify.assert_called_with(self.root,'9.2.0','postflight','qa',{'protected':{}})
            clean.assert_not_called()


class EntryTests(unittest.TestCase):
    @patch('builtins.print')
    def test_no_task_after_failed_preflight(self, output):
        task = Mock()
        with patch.object(runner, 'run', return_value={'errors': ['OBS_ROOT']}) as audit:
            self.assertNotEqual(runner.supervised('build', '4', task), 0)
        task.assert_not_called()
        audit.assert_called_once_with(ROOT, 'preflight', 'build')

    @patch('builtins.print')
    def test_failed_command_still_checks_originals(self, output):
        before = {'errors': []}
        after = {'status': 'PASS', 'errors': []}
        with patch.object(runner, 'run', side_effect=[before, after]) as audit:
            task = Mock(side_effect=OSError('synthetic failure'))
            self.assertNotEqual(runner.supervised('test', '4', task), 0)
        audit.assert_called_with(ROOT, 'postflight', 'test', before=before)
        self.assertEqual(after['task'], 'FAIL')
        self.assertEqual(after['check_status'], 'PASS')
        self.assertEqual(after['status'], 'FAIL')

    @patch('builtins.print')
    def test_successful_command_cannot_mask_changed_state(self, output):
        task = Mock()
        with patch.object(runner, 'run', side_effect=[{'errors': []}, {'status': 'FAIL', 'errors': ['CHANGED']} ]):
            self.assertNotEqual(runner.supervised('build', '4', task), 0)
        task.assert_called_once_with('build', '4')

    def test_postflight_requires_successful_matching_preflight(self):
        pre = {'phase': 'preflight', 'stage': 'test', 'status': 'PASS', 'root': 'a',
               'version': '1.2.3', 'protected': {'qa_state': 'a'}}
        post = dict(pre, phase='postflight')
        for key, bad in [('phase', 'audit'), ('root', 'b'), ('protected', {})]:
            self.assertTrue(guard.compare(dict(pre, **{key:bad}), post))

    def test_ui_uses_synthetic_input_and_no_desktop(self):
        cmake=(ROOT/'CMakeLists.txt').read_text()
        self.assertIn('spatial-fx-panel-ui-tests --hover -platform minimal)',cmake)
        source=(ROOT/'tests/fx_panel_ui_tests.cpp').read_text()
        for cmd in ('QCursor::','SetCursorPos','activateWindow(', 'root.move('):
            self.assertNotIn(cmd,source)

    def test_qa_and_installation_runs_cannot_share_a_proof(self):
        script=(ROOT/'tools/run_shared_qa.ps1').read_text()
        self.assertIn('shared-qa/3`n$variant',script)
        self.assertIn('installed-ready.json',script)
        self.assertIn('if(!$Installed){',script)
        self.assertIn('$loaded[0] -ne "$expectedPlugin',script)

    def test_no_interactive_approval_or_direct_runtime_fallback(self):
        script=(ROOT/'tools/run_shared_qa.ps1').read_text(encoding='utf-8')
        self.assertNotIn('Read-Host',script)
        self.assertIn('PSVersionTable.PSVersion.Major -lt 7',script)
        self.assertLess(script.index('if(!$Batch){'),script.index('Move-Item -LiteralPath $dir'))
        self.assertLess(script.index('$ExpectedDigest -cne $digest'),script.index('Move-Item -LiteralPath $dir'))
        self.assertIn('tools/finish.cmd',(ROOT/'AGENTS.md').read_text(encoding='utf-8'))

    def test_model_entry_points_do_not_drift(self):
        for name in ['README.md', 'CLAUDE.md', 'GEMINI.md', '.github/copilot-instructions.md']:
            self.assertIn('AGENTS.md', (ROOT/name).read_text(encoding='utf-8'))
        for name in ['build', 'test', 'finish']:
            cmd = (ROOT/'tools'/(name+'.cmd')).read_text(encoding='utf-8')
            self.assertIn('guard.cmd" '+name, cmd)
            self.assertIn('exit /b %errorlevel%', cmd)


if __name__=='__main__':
    unittest.main(verbosity=2)
