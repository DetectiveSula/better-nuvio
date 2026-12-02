"""Mocked acceptance/install tests; never connect to or modify a television."""
import copy,json,subprocess,sys,tempfile,unittest
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import device_validation as validation
from test_lab import report

class FakeTV:
    def __init__(self):
        self.boot='b'*32;self.controls=dict(diag=2,gif=1,index=0,cull=0);self.calls=0;self.changed=False;self.key=validation.APPROVED_KEY_SHA
    def state(self):return dict(self.controls,token='never-copy',account='PRIVATE')
    def auto_state(self):return dict(contract=validation.lab.CONTRACT,package_id=validation.lab.PACKAGE,boot=self.boot,status='idle')
    def request(self,path):return dict(contract=validation.lab.CONTRACT,package_id=validation.lab.PACKAGE,key_fingerprint=self.key,error='',restart_requested=False,sequence=0,staged=0,known_good=0,status='disabled',account='PRIVATE')
    def test(self,scene,variant,seconds,output,deadline):
        self.calls+=1;r=validation.lab.validate_report(report(scene=scene,variant=variant,boot=self.boot));validation.lab.write_json(output,r)
        if self.changed:self.controls['diag']=1
        return r

class Acceptance(unittest.TestCase):
    def test_complete_restoration_and_explicit_pending_gates(self):
        with tempfile.TemporaryDirectory() as d:
            tv=FakeTV();r=validation.baseline(tv,Path(d)/'out',5)
            self.assertEqual(tv.calls,4);self.assertEqual(r['status'],'baseline-collection-passed');self.assertTrue(r['runtime_controls_restored'])
            self.assertEqual(r['crash_recovery'],'pending');self.assertFalse(r['adaptive_optimisation_allowed'])
            self.assertNotIn('PRIVATE',(Path(d)/'out/identity-before.json').read_text());self.assertNotIn('never-copy',(Path(d)/'out/identity-before.json').read_text())
    def test_wrong_pairing_before_navigation(self):
        with tempfile.TemporaryDirectory() as d:
            tv=FakeTV();tv.key='0'*64
            with self.assertRaises(validation.lab.LabError):validation.baseline(tv,Path(d)/'out',5)
            self.assertEqual(tv.calls,0)
    def test_runtime_changes_fail_acceptance(self):
        with tempfile.TemporaryDirectory() as d:
            tv=FakeTV();tv.changed=True
            with self.assertRaises(validation.lab.LabError):validation.baseline(tv,Path(d)/'out',5)
            r=validation.lab.load(Path(d)/'out/acceptance.json');self.assertEqual(r['status'],'incomplete');self.assertFalse(r['adaptive_optimisation_allowed'])
    def test_reject_modified_package_before_sdb(self):
        with tempfile.TemporaryDirectory() as d,patch.object(validation.subprocess,'run') as run:
            p=Path(d)/'wrong.tpk';p.write_bytes(b'not-the-approved-package')
            with self.assertRaises(validation.lab.LabError):validation.install(d,p,'TV',Path(d)/'out')
            run.assert_not_called()

class Install(unittest.TestCase):
    def receipt(self,root):validation.lab.write_json(Path(root)/'bootstrap-approval.json',dict(package_sha256=validation.APPROVED_TPK_SHA,scope='install-exact-debug-bootstrap',user_approved=True))
    def test_connected_install_is_exact_and_never_uninstalls(self):
        with tempfile.TemporaryDirectory() as d,patch.object(validation,'bundle',return_value={'package_sha256':validation.APPROVED_TPK_SHA}),patch.object(validation.shutil,'which',return_value='/sdb'),patch.object(validation.subprocess,'run') as run:
            self.receipt(d);run.side_effect=[subprocess.CompletedProcess([],0,b'device\n',b''),subprocess.CompletedProcess([],0,b'install completed',b'')]
            r=validation.install(d,Path(d)/'approved.tpk','TV',Path(d)/'out');self.assertEqual(r['status'],'installed-awaiting-device-verification')
            self.assertEqual(run.call_args_list[1].args[0][3],'install');self.assertNotIn('uninstall',str(run.call_args_list));self.assertEqual(run.call_count,2)
    def test_install_timeout_never_retries(self):
        with tempfile.TemporaryDirectory() as d,patch.object(validation,'bundle',return_value={}),patch.object(validation.shutil,'which',return_value='/sdb'),patch.object(validation.subprocess,'run') as run:
            self.receipt(d);run.side_effect=[subprocess.CompletedProcess([],0,b'device',b''),subprocess.TimeoutExpired('sdb',240)]
            with self.assertRaises(validation.lab.LabError):validation.install(d,Path(d)/'approved.tpk','TV',Path(d)/'out')
            self.assertEqual(run.call_count,2);self.assertEqual(validation.lab.load(Path(d)/'out/installation.json')['status'],'installation-unconfirmed')
    def test_zero_exit_certificate_failure_is_not_success(self):
        with tempfile.TemporaryDirectory() as d,patch.object(validation,'bundle',return_value={}),patch.object(validation.shutil,'which',return_value='/sdb'),patch.object(validation.subprocess,'run') as run:
            self.receipt(d);backend=b'app_id[NuvioDbg01.NuvioPlusDebug] install failed[118, -12], reason: Check certificate error'
            run.side_effect=[subprocess.CompletedProcess([],0,b'device',b''),subprocess.CompletedProcess([],0,backend,b'')]
            with self.assertRaises(validation.lab.LabError):validation.install(d,Path(d)/'approved.tpk','TV',Path(d)/'out')
            r=validation.lab.load(Path(d)/'out/installation.json');self.assertEqual(r['package_manager_failure'],'118, -12')
            self.assertEqual((Path(d)/'out/sdb-install.log').read_bytes(),backend);self.assertEqual(run.call_count,2)
    def test_disconnected_device_does_not_install(self):
        with tempfile.TemporaryDirectory() as d,patch.object(validation,'bundle',return_value={}),patch.object(validation.shutil,'which',return_value='/sdb'),patch.object(validation.subprocess,'run',return_value=subprocess.CompletedProcess([],0,b'offline',b'')) as run:
            self.receipt(d)
            with self.assertRaises(validation.lab.LabError):validation.install(d,Path(d)/'approved.tpk','TV',Path(d)/'out')
            self.assertEqual(run.call_count,1)

if __name__=='__main__':unittest.main()
