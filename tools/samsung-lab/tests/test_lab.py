import base64, copy, importlib.util, json, os, struct, tempfile, unittest
from pathlib import Path
SPEC=importlib.util.spec_from_file_location('samsung_lab',Path(__file__).resolve().parents[1]/'lab.py')
lab=importlib.util.module_from_spec(SPEC);SPEC.loader.exec_module(lab)

def report(variant='baseline',frame=20,**extra):
    x=dict(schema=1,contract=lab.CONTRACT,package_id=lab.PACKAGE,run='a'*32,boot='b'*32,scene='home-scroll',variant=variant,status='done',quality=1,context=1,width=1920,height=1080,rss_peak_mb=100,art_queue_peak=0,uploads=0,stall_count=0,overflow=0,interrupted=0,frames_ms=[frame]*400,draw_ms=[3]*400,update_ms=[1]*400,handoff_ms=[10]*400,input_wait_ms=[8]*20,input_handoff_ms=[20]*20)
    x.update(extra);return x

def elf():
    # A synthetic ELF fixture; never deployed. Includes the contract's complete
    # exported ABI so prepare's bounds/ELF checks run on real binary structures.
    names=b'\0';symbols=bytes(16)
    for name in sorted(lab.REQUIRED_EXPORTS):
        off=len(names);names+=name.encode()+b'\0';symbols+=struct.pack('<IIIBBH',off,1,1,0x12,0,1)
    shoff=52;dataoff=shoff+3*40;h=bytearray(52);h[:7]=b'\x7fELF\1\1\1';struct.pack_into('<HH',h,16,3,40);struct.pack_into('<I',h,32,shoff);struct.pack_into('<HH',h,46,40,3)
    sections=bytes(40)+struct.pack('<10I',0,3,0,0,dataoff,len(names),0,0,1,0)+struct.pack('<10I',0,11,0,0,dataoff+len(names),len(symbols),1,0,4,16)
    return bytes(h)+sections+names+symbols

class Metrics(unittest.TestCase):
    def test_raw_percentile_and_phase_validation(self):
        r=report(frames_ms=[16]*380+[100]*20)
        x=lab.validate_report(r);self.assertEqual(x['metrics']['frame_p95_ms'],16);self.assertEqual(x['metrics']['frame_p99_ms'],100)
        r['frames_ms'][0]=float('nan')
        with self.assertRaises(lab.LabError):lab.validate_report(r)
    def test_privacy_allowlist(self):
        r=report(account='private-account',token='do-not-copy',url='https://private.invalid/secret')
        text=json.dumps(lab.validate_report(r));self.assertNotIn('private',text);self.assertNotIn('do-not-copy',text)
    def test_comparison_bounds(self):
        self.assertEqual(lab.compare(report(),report('gif',16),report())['verdict'],'promising')
        self.assertFalse(lab.compare(report(),report('gif',16),report())['auto_enable'])
        self.assertEqual(lab.compare(report(),report('gif',30),report())['verdict'],'rejected')
        self.assertEqual(lab.compare(report(),report('gif'),report())['verdict'],'no_benefit')
        self.assertEqual(lab.compare(report(),report('gif',16),report(frame=30))['verdict'],'inconclusive')
        self.assertEqual(lab.compare(report(),report('gif',16,quality=9),report())['verdict'],'invalid')
        self.assertEqual(lab.compare(report(),report('gif',16,boot='c'*32),report())['verdict'],'invalid')
    def test_incomplete_never_passes(self):
        for kwargs in [dict(frames_ms=[20]*10),dict(overflow=1),dict(interrupted=1),dict(frames_ms=[0]*400)]:
            with self.assertRaises(lab.LabError):lab.validate_report(report(**kwargs))
    def test_no_input_is_unknown(self):
        r=lab.validate_report(report(input_wait_ms=[],input_handoff_ms=[]))
        self.assertIsNone(r['metrics']['input_handoff_ms_p95'])
    def test_urls(self):
        for url in ['https://192.168.0.1','http://user@192.168.0.1','http://example.com','http://8.8.8.8','http://127.0.0.1/x?token=secret']:
            with self.assertRaises(lab.LabError):lab.private_url(url)
    def test_historical_import_does_not_copy_titles(self):
        with tempfile.TemporaryDirectory() as d:
            a=Path(d)/'raw';b=Path(d)/'report';a.write_text('[account] password=SECRET\n[qd] 3000.0ms ev=0.1 bomb=0.0 upd=1.0 clr=0.2 des=2990.0 aux=0.0 swap=8.0 "PRIVATE TITLE"\n[gif] 135 quadros em 3120 ms\n')
            lab.collect_log(a,b);s=b.read_text();self.assertNotIn('PRIVATE',s);self.assertNotIn('SECRET',s);self.assertEqual(json.loads(s)['stalls'][0]['des'],2990)

class Updates(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp=tempfile.TemporaryDirectory();cls.keys=lab.init_state(Path(cls.temp.name)/'keys')
    @classmethod
    def tearDownClass(cls):cls.temp.cleanup()
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.root=Path(self.temp.name)/'state';self.root.mkdir();(self.root/'private').mkdir()
        import shutil
        for a,b in [(self.keys/'private/signing.pem',self.root/'private/signing.pem'),(self.keys/'public.pem',self.root/'public.pem')]:shutil.copy2(a,b)
        self.library=Path(self.temp.name)/'fixture.so';self.library.write_bytes(elf());self.validation=Path(self.temp.name)/'validation.json'
        lab.write_json(self.validation,dict(library_sha256=lab.digest(elf()),regression='pass',sanitizers='pass',visual='pass',fixture_only=True))
    def tearDown(self):self.temp.cleanup()
    def candidate(self):return lab.prepare(self.root,self.library,self.validation,1)
    def test_abi_and_exports(self):
        self.assertEqual(lab.elf_info(elf())['abi'],'armv7-softfp')
        b=bytearray(elf());struct.pack_into('<I',b,36,0x400)
        with self.assertRaises(lab.LabError):lab.elf_info(b)
        with self.assertRaises(lab.LabError):lab.elf_info(elf()[:52])
    def test_approval_and_signed_publication(self):
        c=self.candidate();self.assertFalse((self.root/'published/latest.json').exists())
        with self.assertRaises((lab.LabError,FileNotFoundError)):lab.publish(self.root,1)
        with self.assertRaises(lab.LabError):lab.approve(self.root,1,'0'*64)
        lab.approve(self.root,1,c['manifest_sha256']);lab.publish(self.root,1)
        env=lab.load(self.root/'published/latest.json');raw=base64.b64decode(env['payload']);sig=Path(self.temp.name)/'sig';sig.write_bytes(base64.b64decode(env['signature']))
        lab.run_command(['openssl','dgst','-sha256','-verify',str(self.root/'public.pem'),'-signature',str(sig)],input=raw)
        with self.assertRaises(lab.LabError):lab.publish(self.root,1)
    def test_tampering_after_approval(self):
        c=self.candidate();lab.approve(self.root,1,c['manifest_sha256']);(self.root/'candidates/1/core.so').write_bytes(b'changed')
        with self.assertRaises(lab.LabError):lab.publish(self.root,1)
    def test_validation_bound_to_exact_bytes(self):
        checks=lab.load(self.validation);checks['library_sha256']='0'*64;lab.write_json(self.validation,checks)
        with self.assertRaises(lab.LabError):self.candidate()
    def test_failed_validation_never_candidate(self):
        checks=lab.load(self.validation);checks['visual']='fail';lab.write_json(self.validation,checks)
        with self.assertRaises(lab.LabError):self.candidate()

if __name__=='__main__':unittest.main()
