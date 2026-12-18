"""Offline fixtures only: no services, SQL, or real realm files are touched."""
import argparse
import importlib.util
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

SPEC = importlib.util.spec_from_file_location('incremental_release', Path(__file__).with_name('incremental_release.py'))
release = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(release)

class IncrementalTests(unittest.TestCase):
    def setUp(self):
        self.parent = Path('D:/1.05/compat-audit-20261202/incremental-tests').resolve()
        self.parent.mkdir(parents=True, exist_ok=True)
        self.root = Path(tempfile.mkdtemp(prefix='fixture-', dir=self.parent))
        self.source = self.root/'source'; self.target = self.root/'target'; self.patch = self.root/'patch'
        self.source.mkdir(); self.target.mkdir()
        (self.source/'new.txt').write_text('new', encoding='utf-8')
        (self.target/'managed.txt').write_text('old', encoding='utf-8')
    def tearDown(self):
        self.root.resolve().relative_to(self.parent)
        shutil.rmtree(self.root)
    def stage(self, target='managed.txt'):
        mapping = self.root/'mapping.json'
        mapping.write_text(json.dumps({'files':[{'source':'new.txt','target':target}]}), encoding='utf-8')
        release.stage(argparse.Namespace(source=str(self.source), baseline=str(self.target), output=str(self.patch), mapping=str(mapping), id='fixture-01', scope='test only', zip=False))
    def apply(self, check=False):
        args = ['powershell.exe','-NoProfile','-ExecutionPolicy','Bypass','-File',str(self.patch/'Apply-Patch.ps1'),'-TargetRoot',str(self.target)]
        if check: args.append('-CheckOnly')
        return subprocess.run(args, capture_output=True, text=True, errors='replace')
    def test_preflight_application_and_idempotence(self):
        self.stage(); checked=self.apply(True)
        self.assertEqual(checked.returncode,0,checked.stderr)
        self.assertEqual((self.target/'managed.txt').read_text(),'old')
        applied=self.apply(); self.assertEqual(applied.returncode,0,applied.stderr)
        self.assertEqual((self.target/'managed.txt').read_text(),'new')
        self.assertTrue(list((self.target/'patch-backups').rglob('managed.txt')))
        again=self.apply(); self.assertEqual(again.returncode,0,again.stderr)
        self.assertIn('already applied',again.stdout.lower())
    def test_baseline_conflict_does_not_overwrite(self):
        self.stage(); (self.target/'managed.txt').write_text('user-customized')
        result=self.apply();self.assertNotEqual(result.returncode,0)
        self.assertEqual((self.target/'managed.txt').read_text(),'user-customized')
        self.assertFalse((self.target/'patch-backups').exists())
    def test_tampered_payload_is_rejected(self):
        self.stage();(self.patch/'payload/managed.txt').write_text('tampered')
        self.assertNotEqual(self.apply().returncode,0)
        self.assertEqual((self.target/'managed.txt').read_text(),'old')
    def test_instance_files_and_traversal_cannot_be_staged(self):
        for target in ['runtime/my.ini','data/mysql/role.ibd','runtime/private/appsettings.json','开区管理控制台/console.json','../outside.txt']:
            with self.assertRaises(ValueError):self.stage(target)
        self.assertFalse(self.patch.exists())
    def test_explicit_known_prior_build_is_allowed_without_accepting_custom_changes(self):
        self.stage();(self.target/'managed.txt').write_text('known-intermediate-build')
        manifest=self.patch/'patch-manifest.json';data=json.loads(manifest.read_text(encoding='utf-8'))
        data['files'][0]['accepted_before_sha256']=[release.digest(self.target/'managed.txt')]
        manifest.write_text(json.dumps(data),encoding='utf-8')
        result=self.apply();self.assertEqual(result.returncode,0,result.stderr)
        self.assertEqual((self.target/'managed.txt').read_text(),'new')
    def test_missing_file_that_should_exist_is_not_an_approved_baseline(self):
        self.stage();(self.target/'managed.txt').unlink()
        result=self.apply();self.assertNotEqual(result.returncode,0)
        self.assertFalse((self.target/'managed.txt').exists())
    def test_applier_independently_rejects_console_private_configuration(self):
        self.stage();manifest=self.patch/'patch-manifest.json';data=json.loads(manifest.read_text(encoding='utf-8'))
        data['files'][0]['path']='开区管理控制台/console.json'
        manifest.write_text(json.dumps(data,ensure_ascii=False),encoding='utf-8')
        result=self.apply();self.assertNotEqual(result.returncode,0)
        self.assertIn('Protected instance file',result.stderr)

if __name__=='__main__': unittest.main()
