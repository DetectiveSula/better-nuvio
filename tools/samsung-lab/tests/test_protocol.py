"""Loopback fixtures only: no television, deployment or private application data."""
import importlib.util,json,threading,tempfile,unittest,urllib.parse,urllib.request,http.server,io,contextlib
from pathlib import Path
from unittest.mock import patch
from test_lab import lab,report

class Protocol(unittest.TestCase):
    def test_actual_http_client_suite_and_restore(self):
        state={'run':None,'scene':None,'variant':None,'starts':0,'cancels':0}
        owner=self
        class Handler(http.server.BaseHTTPRequestHandler):
            def log_message(self,*args):pass
            def reply(self,obj):
                b=json.dumps(obj).encode();self.send_response(200);self.send_header('Content-Length',str(len(b)));self.end_headers();self.wfile.write(b)
            def do_GET(self):
                if self.path=='/perf/state':return self.reply({'token':'a'*64,'state':{}})
                if self.path=='/perf/auto/state':return self.reply(dict(contract=lab.CONTRACT,package_id=lab.PACKAGE,status='done',run=state['run']))
                if self.path=='/perf/auto/report?run='+str(state['run']):
                    return self.reply(report(state['variant'],run=state['run'],scene=state['scene']))
                self.send_error(404)
            def do_POST(self):
                owner.assertEqual(self.headers.get('X-Nuvio-Perf-Token'),'a'*64)
                data=urllib.parse.parse_qs(self.rfile.read(int(self.headers['Content-Length'])).decode())
                if self.path=='/perf/auto/start':
                    state.update({k:data[k][0] for k in ('run','scene','variant')});state['starts']+=1
                elif self.path=='/perf/auto/cancel':state['cancels']+=1
                else:self.send_error(404);return
                self.reply({'ok':1})
        server=http.server.ThreadingHTTPServer(('127.0.0.1',0),Handler);thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
        try:
            tv=lab.TV('http://127.0.0.1:'+str(server.server_port))
            with tempfile.TemporaryDirectory() as d:
                result=lab.suite(tv,Path(d)/'evidence','gif',5)
                self.assertFalse(result['stopped']);self.assertFalse(result['auto_enabled'])
                self.assertEqual(len(result['results']),4);self.assertEqual(state['starts'],12);self.assertEqual(state['cancels'],12)
                self.assertEqual(len(list((Path(d)/'evidence').glob('*.json'))),13)
                self.assertTrue(all(r['verdict']=='no_benefit' for r in result['results']))
        finally:server.shutdown();server.server_close();thread.join()
    def test_update_server_exposes_only_public_exact_paths(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d);(root/'private').mkdir();(root/'private/signing.pem').write_text('SECRET')
            (root/'published/artifacts').mkdir(parents=True);(root/'published/latest.json').write_text('{}')
            artifact=root/'published/artifacts'/('a'*64+'.so');artifact.write_bytes(b'FIXTURE')
            servers=[]
            with patch.object(lab.UpdateServer,'serve_forever',lambda server,**kw:servers.append(server)),contextlib.redirect_stdout(io.StringIO()):lab.serve(root,'127.0.0.1',0)
            server=servers[0];thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
            http=urllib.request.build_opener(urllib.request.ProxyHandler({}));base='http://127.0.0.1:'+str(server.server_port)
            try:
                with http.open(base+'/debug/latest.json') as r:self.assertEqual(r.read(),b'{}')
                with http.open(base+'/artifacts/'+artifact.name) as r:self.assertEqual(r.read(),b'FIXTURE')
                for path in ('/private/signing.pem','/../private/signing.pem','/debug/latest.json?other=1','/candidates/1/core.so'):
                    with self.assertRaises(urllib.error.HTTPError):http.open(base+path)
                artifact.unlink();artifact.symlink_to(root/'private/signing.pem')
                with self.assertRaises(urllib.error.HTTPError):http.open(base+'/artifacts/'+artifact.name)
            finally:server.shutdown();server.server_close();thread.join()
    def test_timeout_always_cancels(self):
        class Fake(lab.TV):
            def __init__(self):self.canceled=False
            def state(self):return {}
            def auto_state(self):return {'run':'wrong','status':'measuring'}
            def request(self,*args):return {}
            def cancel(self):self.canceled=True
        fake=Fake()
        with tempfile.TemporaryDirectory() as d:
            with self.assertRaises(lab.LabError):fake.test('home-idle','baseline',5,Path(d)/'out',deadline=0)
        self.assertTrue(fake.canceled)

if __name__=='__main__':unittest.main()
