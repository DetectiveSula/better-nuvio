#!/usr/bin/env python3
"""Bounded Samsung Debug tests, numeric evidence, and approval-gated local updates.
Standard library only. Never edits source, invokes Git, clears app data, or deploys
an update without an explicit approval receipt. See README.md for the bootstrapping
boundary and recovery requirements.
"""
from __future__ import annotations
import argparse, base64, hashlib, http.server, ipaddress, json, math, os, re
import secrets, shutil, socket, statistics, struct, subprocess, sys, threading, time
import urllib.error, urllib.parse, urllib.request, uuid
from pathlib import Path

PACKAGE = 'NuvioDbg01.NuvioPlusDebug'
CONTRACT = 's90c-debug-lab-v1'
SCENES = ('home-idle', 'home-scroll', 'settings-scroll', 'profiles-preview')
VARIANTS = ('baseline', 'gif', 'index', 'cull')
MAX_BYTES = 64 * 1024 * 1024
REQUIRED_EXPORTS = set("nv_tpk_iniciar nv_tpk_quadro nv_tpk_config nv_tpk_tecla nv_tpk_log nv_tpk_ciclo nv_tpk_video_registrar nv_tpk_video_evento nv_tpk_video_registrar_aspecto nv_tpk_video_registrar_faixas nv_tpk_video_faixa nv_tpk_video_faixas_fim nv_tpk_video_legenda nv_tpk_apps_registrar nv_tpk_app nv_tpk_voz_registrar nv_tpk_texto_valor nv_tpk_texto_fim nv_tpk_lab_contract nv_tpk_debug_host_take nv_tpk_debug_host_publish".split())
ROOT = Path(__file__).resolve().parents[2]
DEFAULT_STATE = ROOT / 'build' / 'samsung-lab'

class LabError(RuntimeError): pass

def canonical(obj): return json.dumps(obj, sort_keys=True, separators=(',', ':'), allow_nan=False).encode()
def digest(data): return hashlib.sha256(data).hexdigest()
def load(path): return json.loads(Path(path).read_text())
def atomic(path, data, private=False):
    path=Path(path); path.parent.mkdir(parents=True, exist_ok=True)
    tmp=path.with_name(path.name+'.'+secrets.token_hex(6)+'.tmp')
    try:
        fd=os.open(tmp, os.O_WRONLY|os.O_CREAT|os.O_EXCL, 0o600 if private else 0o644)
        with os.fdopen(fd,'wb') as f: f.write(data); f.flush(); os.fsync(f.fileno())
        os.replace(tmp,path)
    finally: tmp.unlink(missing_ok=True)

def write_json(path,obj,private=False): atomic(path,canonical(obj)+b'\n',private)
def run_command(argv, **kwargs):
    result=subprocess.run(argv, capture_output=True, timeout=60, **kwargs)
    if result.returncode: raise LabError('Command failed: '+Path(argv[0]).name)  # no key/credential stderr
    return result.stdout

def private_url(url):
    p=urllib.parse.urlsplit(url)
    if p.scheme!='http' or not p.hostname or p.username or p.password or p.query or p.fragment:
        raise LabError('Use a plain local-network HTTP URL with no credentials/query')
    try: addr=ipaddress.ip_address(p.hostname)
    except ValueError: raise LabError('Use the TV/Mac numeric IP; DNS redirects are not accepted')
    if addr.version!=4 or not any(addr in ipaddress.ip_network(net) for net in ('10.0.0.0/8','172.16.0.0/12','192.168.0.0/16','127.0.0.0/8')) or p.path not in ('','/'):
        raise LabError('Only private or loopback addresses are accepted')
    try:
        port=p.port
    except ValueError:raise LabError('Invalid port')
    return url.rstrip('/')

class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self,*args,**kwargs): raise LabError('Redirect rejected')

class TV:
    def __init__(self,url,timeout=8):
        self.base=private_url(url); self.timeout=timeout; self.token=None
        self.http=urllib.request.build_opener(urllib.request.ProxyHandler({}),NoRedirect())
    def request(self,path,body=None):
        headers={}; data=None
        if body is not None:
            if self.token is None: self.state()
            data=urllib.parse.urlencode(body).encode();headers={'Content-Type':'application/x-www-form-urlencoded','X-Nuvio-Perf-Token':self.token}
        req=urllib.request.Request(self.base+path,data=data,headers=headers)
        try:
            with self.http.open(req,timeout=self.timeout) as r:
                b=r.read(2*1024*1024+1)
                if len(b)>2*1024*1024: raise LabError('Device reply exceeded 2 MiB')
                return json.loads(b)
        except (OSError,ValueError,urllib.error.HTTPError) as e: raise LabError('TV request failed: '+path) from e
    def state(self):
        x=self.request('/perf/state');self.token=x.get('token')
        if not isinstance(self.token,str) or not re.fullmatch('[0-9a-f]{64}',self.token):raise LabError('Invalid debug session token')
        return x['state']
    def auto_state(self):
        x=self.request('/perf/auto/state')
        if x.get('contract')!=CONTRACT or x.get('package_id')!=PACKAGE:raise LabError('Bootstrap host/native contract required')
        return x
    def cancel(self): return self.request('/perf/auto/cancel',{'cancel':'1'})
    def test(self,scene,variant,seconds,output,deadline=100):
        if scene not in SCENES or variant not in VARIANTS or not 5<=seconds<=60:raise LabError('Unsupported test recipe')
        run=uuid.uuid4().hex;self.state();self.auto_state()
        self.request('/perf/auto/start',{'run':run,'scene':scene,'variant':variant,'seconds':seconds})
        end=time.monotonic()+deadline
        try:
            while time.monotonic()<end:
                x=self.auto_state()
                if x.get('run')!=run:raise LabError('Test ownership changed; no result accepted')
                if x.get('status') in ('done','invalid','canceled'):
                    report=self.request('/perf/auto/report?run='+run)
                    checked=validate_report(report)
                    write_json(output,checked)
                    return checked
                time.sleep(.5)
            raise LabError('Test deadline reached')
        except LabError:
            write_json(Path(output).with_suffix('.failure.json'),{'schema':1,'contract':CONTRACT,'run':run,'scene':scene,'variant':variant,'status':'invalid','failure':'transport-protocol-or-deadline','measurements_available':False})
            raise
        finally:
            # Server-side lease and watchdog also recover if the Mac disappears.
            try:self.cancel()
            except LabError:pass

def numeric_list(x,name,maximum=8192):
    if not isinstance(x,list) or not 0<len(x)<=maximum or any(isinstance(v,bool) or not isinstance(v,(int,float)) or not math.isfinite(v) or v<0 or v>120000 for v in x):
        raise LabError('Invalid numeric samples: '+name)
    return x

def percentile(xs,p):
    ys=sorted(xs);return ys[max(0,math.ceil(len(ys)*p/100)-1)]

def validate_report(r):
    if not isinstance(r,dict) or r.get('schema')!=1 or r.get('contract')!=CONTRACT or r.get('package_id')!=PACKAGE:raise LabError('Wrong report contract')
    if r.get('scene') not in SCENES or r.get('variant') not in VARIANTS or r.get('status') not in ('done','invalid','canceled'):raise LabError('Invalid recipe/status')
    for key in ('run','boot'):
        if not re.fullmatch('[0-9a-f]{32}',str(r.get(key,''))):raise LabError('Invalid opaque run/boot identifier')
    # Construct an allowlisted result: no raw log lines, URLs, titles or accounts.
    out={k:r[k] for k in ('schema','contract','package_id','run','boot','scene','variant','status')}
    for key in ('quality','context','width','height','rss_peak_mb','art_queue_peak','uploads','stall_count','overflow','interrupted'):
        v=r.get(key)
        if v is None and key=='rss_peak_mb':out[key]=None;continue
        if isinstance(v,bool) or not isinstance(v,(int,float)) or not math.isfinite(v) or v<0 or v>2**53:raise LabError('Invalid metadata: '+key)
        out[key]=v
    for key in ('frames_ms','draw_ms','update_ms','handoff_ms','input_wait_ms','input_handoff_ms','art_total_ms','art_decode_ms','art_upload_queue_ms','art_upload_ms'):
        x=r.get(key,[])
        if not x and (key.startswith('input_') or key.startswith('art_')):out[key]=[]
        elif not x and r['status']!='done':out[key]=[]
        else:out[key]=numeric_list(x,key)
    if any(len(out[k])!=len(out['art_total_ms']) for k in ('art_decode_ms','art_upload_queue_ms','art_upload_ms')):raise LabError('Mismatched artwork phase samples')
    out['failure_code']=int(r.get('failure_code',0))
    if out['failure_code'] not in range(9):raise LabError('Unknown device failure code')
    n=len(out['frames_ms'])
    if any(len(out[k])!=n for k in ('draw_ms','update_ms','handoff_ms')):raise LabError('Mismatched phase samples')
    if r['status']=='done' and (n<100 or sum(out['frames_ms'])<4500 or out['overflow'] or out['interrupted']):raise LabError('Incomplete/overflowed run cannot pass')
    xs=out['frames_ms']
    if any(v<=0 for v in xs):raise LabError('Nonpositive frame interval')
    out['metrics']={} if not xs else {'frames':n,'fps':1000*n/sum(xs), 'frame_p50_ms':percentile(xs,50),'frame_p95_ms':percentile(xs,95),'frame_p99_ms':percentile(xs,99),'worst_ms':max(xs),'over33_ratio':sum(x>33 for x in xs)/n}
    for name in ('draw_ms','update_ms','handoff_ms','input_wait_ms','input_handoff_ms','art_total_ms','art_decode_ms','art_upload_queue_ms','art_upload_ms'):
        xs=out[name]
        out['metrics'][name+'_p95']=percentile(xs,95) if xs else None
        out['metrics'][name+'_max']=max(xs) if xs else None
    out['findings']=[]
    for phase in ('draw_ms','update_ms'):
        count=sum(v>=100 for v in out[phase])
        if count:out['findings'].append({'kind':'main-thread-stall','phase':phase,'count':count,'worst_ms':max(out[phase]),'root_cause':'unattributed; inspect existing detailed spans'})
    out['evidence_gaps']=['GPU execution and panel presentation are not measured','Input is synthetic queue-to-handoff, not physical remote-to-photon']
    if not out['art_total_ms']:out['evidence_gaps'].append('No artwork completion observed; loading latency is unknown')
    return out

def compare(a,b,a2):
    reports=[validate_report(x) for x in (a,b,a2)]
    a,b,a2=reports
    stable=('boot','scene','quality','context','width','height')
    if any(x['status']!='done' for x in reports) or a['variant']!='baseline' or a2['variant']!='baseline' or b['variant']=='baseline':return {'verdict':'invalid','reason':'Incomplete A/B/A or wrong roles'}
    if any(x[k]!=a[k] for x in reports for k in stable):return {'verdict':'invalid','reason':'Device, scene, quality or session changed'}
    am,bm,cm=[x['metrics'] for x in reports]
    def drift(k):return abs(cm[k]-am[k])/max(am[k],.001)
    if drift('fps')>.10 or drift('frame_p95_ms')>.10:return {'verdict':'inconclusive','reason':'Baseline drift exceeds 10%'}
    base={k:(am[k]+cm[k])/2 for k in ('fps','frame_p95_ms','worst_ms')}
    regressions=[]
    if bm['fps']<base['fps']*.95:regressions.append('fps')
    if bm['frame_p95_ms']>base['frame_p95_ms']*1.10+.5:regressions.append('frame_p95')
    if bm['worst_ms']>max(am['worst_ms'],cm['worst_ms'])*1.25+10:regressions.append('stall')
    for k in ('input_handoff_ms_p95','input_handoff_ms_max'):
        if bm.get(k) is not None and am.get(k) is not None and cm.get(k) is not None and bm[k]>max(am[k],cm[k])*1.1+5:regressions.append(k)
    k='art_total_ms_p95'
    if all(x.get(k) is not None for x in (am,bm,cm)) and bm[k]>max(am[k],cm[k])*1.15+20:regressions.append('artwork')
    memories=[x['rss_peak_mb'] for x in reports]
    if all(x is not None for x in memories) and memories[1]>max(memories[0],memories[2])*1.15+10:regressions.append('memory')
    if regressions:return {'verdict':'rejected','reason':'Regression','metrics':regressions,'restore_runtime':True}
    better=bm['fps']>=base['fps']*1.05 or bm['frame_p95_ms']<=base['frame_p95_ms']*.90 or (base['worst_ms']>=100 and bm['worst_ms']<=base['worst_ms']*.7)
    # A/B/A is a screening result, not a certificate to enable optimisations.
    return {'verdict':'promising' if better else 'no_benefit','reason':'Requires repeated matched trials and visual approval' if better else 'No material benefit','auto_enable':False,'restore_runtime':True}

def elf_info(data):
    if len(data)<52 or data[:7]!=b'\x7fELF\x01\x01\x01':raise LabError('Expected ELF32 little-endian ARM library')
    typ,machine=struct.unpack_from('<HH',data,16);flags=struct.unpack_from('<I',data,36)[0]
    if typ!=3 or machine!=40 or flags&0x400:raise LabError('Wrong ELF ABI/type; ARM softfp required')
    shoff=struct.unpack_from('<I',data,32)[0];ent,num=struct.unpack_from('<HH',data,46)
    if ent!=40 or not num or shoff+ent*num>len(data):raise LabError('ELF section headers required for ABI verification')
    sections=[struct.unpack_from('<10I',data,shoff+k*ent) for k in range(num)];exports=set()
    for sh in sections:
        if sh[1]!=11:continue
        off,size,link,entry=sh[4],sh[5],sh[6],sh[9]
        if entry!=16 or size%entry or off+size>len(data) or link>=num:raise LabError('Invalid dynamic symbol table')
        st=sections[link];strings=data[st[4]:st[4]+st[5]]
        if len(strings)!=st[5]:raise LabError('Invalid symbol string table')
        for pos in range(off,off+size,entry):
            name,value,length,info,other,index=struct.unpack_from('<IIIBBH',data,pos)
            if index and info&15==2 and info>>4 in (1,2) and other&3==0:
                end=strings.find(b'\0',name)
                if end<name:raise LabError('Invalid symbol name')
                exports.add(strings[name:end].decode('ascii',errors='strict'))
    missing=REQUIRED_EXPORTS-exports
    if missing:raise LabError('Library lacks bootstrap ABI exports: '+', '.join(sorted(missing)))
    return {'abi':'armv7-softfp','bytes':len(data),'sha256':digest(data),'required_exports':sorted(REQUIRED_EXPORTS)}

def init_state(root):
    root=Path(root);(root/'private').mkdir(parents=True,exist_ok=True);os.chmod(root/'private',0o700)
    key=root/'private/signing.pem';pub=root/'public.pem'
    if not key.exists():run_command(['openssl','genrsa','-out',str(key),'2048']);os.chmod(key,0o600)
    if not pub.exists():atomic(pub,run_command(['openssl','rsa','-in',str(key),'-pubout']))
    if not (root/'settings.json').exists():write_json(root/'settings.json',{'schema':1,'channel':'s90c-debug','package_id':PACKAGE,'max_cycles':3,'contract':CONTRACT})
    return root

def prepare(root,library,validation,sequence):
    root=init_state(root);data=Path(library).read_bytes()
    if len(data)>MAX_BYTES:raise LabError('Library exceeds 64 MiB')
    info=elf_info(data);checks=load(validation)
    required=('regression','sanitizers','visual')
    if checks.get('library_sha256')!=info['sha256'] or any(checks.get(k)!='pass' for k in required):raise LabError('Passing validation must bind to this exact library SHA-256')
    if not isinstance(sequence,int) or sequence<1:raise LabError('Positive debug sequence required')
    folder=root/'candidates'/str(sequence)
    if folder.exists():raise LabError('Sequence already exists')
    folder.mkdir(parents=True)
    atomic(folder/'core.so',data)
    manifest={'schema':1,'channel':'s90c-debug','package_id':PACKAGE,'contract':CONTRACT,'sequence':sequence,'abi':info['abi'],'required_exports':info['required_exports'],'sha256':info['sha256'],'size':info['bytes'],'artifact':'/artifacts/'+info['sha256']+'.so','expires_utc':int(time.time())+7*86400,'validation_sha256':digest(canonical(checks))}
    atomic(folder/'manifest.json',canonical(manifest));write_json(folder/'validation.json',checks)
    return {'candidate':sequence,'manifest_sha256':digest(canonical(manifest)),'library_sha256':info['sha256'],'status':'awaiting_human_approval'}

def approve(root,sequence,confirm):
    root=Path(root);folder=root/'candidates'/str(sequence);data=(folder/'manifest.json').read_bytes();m=json.loads(data)
    if not secrets.compare_digest(digest(data),confirm):raise LabError('Approval must name the exact manifest SHA-256')
    checks=load(folder/'validation.json')
    if digest(canonical(checks))!=m['validation_sha256'] or checks.get('library_sha256')!=m['sha256'] or any(checks.get(k)!='pass' for k in ('regression','sanitizers','visual')):raise LabError('Validation changed or failed')
    if digest((folder/'core.so').read_bytes())!=m['sha256']:raise LabError('Candidate bytes changed')
    write_json(folder/'approval.json',{'schema':1,'manifest_sha256':confirm,'approved_utc':int(time.time()),'scope':'debug-deployment-only'},private=True)
    return {'approved':sequence,'manifest_sha256':confirm}

def publish(root,sequence):
    root=Path(root);folder=root/'candidates'/str(sequence);raw=(folder/'manifest.json').read_bytes();m=json.loads(raw);a=load(folder/'approval.json')
    if a.get('manifest_sha256')!=digest(raw) or a.get('scope')!='debug-deployment-only':raise LabError('Explicit matching human approval receipt required')
    checks=load(folder/'validation.json');core=(folder/'core.so').read_bytes()
    if digest(core)!=m['sha256'] or digest(canonical(checks))!=m['validation_sha256'] or m['expires_utc']<=time.time():raise LabError('Candidate changed or expired')
    latest=root/'published/latest.json'
    if latest.exists() and load(latest)['manifest']['sequence']>=sequence:raise LabError('Debug sequences must increase')
    elf_info(core)
    artifact=root/'published/artifacts'/(m['sha256']+'.so');atomic(artifact,core)
    signature=run_command(['openssl','dgst','-sha256','-sign',str(root/'private/signing.pem')],input=raw)
    envelope={'payload':base64.b64encode(raw).decode(),'signature':base64.b64encode(signature).decode(),'manifest':m}
    write_json(latest,envelope)
    return {'published':sequence,'sha256':m['sha256']}

def signed_command(root,tv,action,server=None,sequence=None):
    import fcntl
    root=Path(root)
    public=run_command(['openssl','rsa','-pubin','-in',str(root/'public.pem'),'-outform','DER'])
    peer=tv.request('/perf/update/state')
    if peer.get('contract')!=CONTRACT or peer.get('package_id')!=PACKAGE or peer.get('key_fingerprint')!=digest(public):raise LabError('TV bootstrap is not paired to this Mac key')
    if action not in ('configure','check','activate','rollback','disable'):raise LabError('Unknown signed command')
    payload={'contract':CONTRACT,'package_id':PACKAGE,'action':action,'expires_utc':int(time.time())+120}
    if action=='configure':
        value=private_url(server)
        if urllib.parse.urlsplit(value).path not in ('','/'):raise LabError('Update server URL must be its root')
        payload['server']=value+'/'
    if action=='activate':
        if sequence is None:raise LabError('Activation requires an approved sequence')
        folder=root/'candidates'/str(sequence);raw=(folder/'manifest.json').read_bytes();approval=load(folder/'approval.json');m=json.loads(raw)
        if approval.get('manifest_sha256')!=digest(raw) or approval.get('scope')!='debug-deployment-only':raise LabError('Deployment approval required')
        latest=load(root/'published/latest.json')
        if base64.b64decode(latest['payload'])!=raw:raise LabError('Publish this approved candidate first')
        payload.update(sequence=sequence,sha256=m['sha256'])
        tv.cancel() # tests are canceled before an approved restart; no settings/data reset
    lock=root/'private/commands.lock';lock.parent.mkdir(parents=True,exist_ok=True)
    with lock.open('a+b') as f:
        os.chmod(lock,0o600);fcntl.flock(f,fcntl.LOCK_EX)
        counterfile=root/'private/command-counter.json';counter=load(counterfile).get('counter',0) if counterfile.exists() else 0
        # Time-derived lower bound keeps a freshly restored Mac state ahead of
        # old commands; host still enforces strictly increasing counters.
        payload['counter']=max(counter+1,int(time.time()*1000));write_json(counterfile,{'counter':payload['counter']},private=True)
        raw=canonical(payload);sig=run_command(['openssl','dgst','-sha256','-sign',str(root/'private/signing.pem')],input=raw)
    envelope=canonical({'payload':base64.b64encode(raw).decode(),'signature':base64.b64encode(sig).decode()})
    tv.request('/perf/update/command',{'envelope':base64.b64encode(envelope).decode()})
    return {'queued':action,'counter':payload['counter'],'deployment_approved':action=='activate'}

def sdb_restart(serial):
    if not re.fullmatch('[A-Za-z0-9_.:]+',serial) or serial.startswith('-'):raise LabError('Invalid SDB serial')
    exe=shutil.which('sdb')
    if not exe:raise LabError('SDB is required for unattended process recovery')
    # Fixed Debug app ID and argument arrays: no commands from device/log text.
    subprocess.run([exe,'-s',serial,'shell','app_launcher','-k',PACKAGE],capture_output=True,timeout=15)
    result=subprocess.run([exe,'-s',serial,'shell','app_launcher','-s',PACKAGE],capture_output=True,timeout=15)
    text=result.stdout.decode(errors='replace')
    if 'successfully launched' not in text:
        result=subprocess.run([exe,'-s',serial,'shell','0','was_execute',PACKAGE],capture_output=True,timeout=15)
        text=result.stdout.decode(errors='replace')
        if not re.search(r'app_id\['+re.escape(PACKAGE)+r'\].*(?:launched|resumed)',text):raise LabError('SDB did not confirm Debug relaunch')
    return {'relaunched':PACKAGE}

def watch(tv,output,variant,seconds,cycles,minutes,serial=None):
    if not 1<=minutes<=60 or not 1<=cycles<=3:raise LabError('Watch is bounded to 60 minutes and three suites')
    out=Path(output)
    if out.exists():raise LabError('Choose a fresh watch evidence directory')
    out.mkdir(parents=True);events=[];end=time.monotonic()+minutes*60;recoveries=0;completed=0;failures=0
    try:
        while time.monotonic()<end and completed<cycles:
            try:tv.state();failures=0
            except LabError:
                failures+=1
                if failures>=3:
                    if not serial or recoveries>=2:raise LabError('Device unavailable; bounded recovery exhausted or SDB not configured')
                    sdb_restart(serial);recoveries+=1;failures=0;events.append({'event':'debug-relaunch','attempt':recoveries});write_json(out/'events.json',events)
                time.sleep(2);continue
            tv.auto_state()  # incompatible bootstrap is not treated as a crash
            result=suite(tv,out/('suite-'+str(completed)),variant,seconds,1,end);completed+=1
            events.append({'event':'suite-complete','index':completed,'stopped':result['stopped']});write_json(out/'events.json',events)
            if result['stopped']:break
        return {'completed_suites':completed,'relaunches':recoveries,'events':events,'source_edits':False,'automatic_deployments':False}
    finally:
        try:tv.cancel()
        except LabError:pass

class UpdateServer(http.server.ThreadingHTTPServer): daemon_threads=True

def serve(root,bind,port):
    root=Path(root).resolve();private_url(f'http://{bind}:{port}')
    class Handler(http.server.BaseHTTPRequestHandler):
        def do_GET(self):
            try:
                if self.path=='/debug/latest.json':path=root/'published/latest.json';kind='application/json'
                elif re.fullmatch('/artifacts/[0-9a-f]{64}\.so',self.path):path=root/'published/artifacts'/self.path.rsplit('/',1)[1];kind='application/octet-stream'
                else:self.send_error(404);return
                if any(p.is_symlink() for p in (root/'published',path.parent,path)):self.send_error(403);return
                data=path.read_bytes();self.send_response(200);self.send_header('Content-Type',kind);self.send_header('Content-Length',str(len(data)));self.send_header('Cache-Control','no-store');self.end_headers();self.wfile.write(data)
            except FileNotFoundError:self.send_error(404)
        def log_message(self,*args):pass
    server=UpdateServer((bind,port),Handler)
    print(json.dumps({'listening':f'http://{bind}:{server.server_port}','read_only':True}),flush=True)
    server.serve_forever(poll_interval=.5)

def collect_log(path,output):
    # Import historical logs without copying their account data into reports.
    windows=[];stalls=[];input_windows=[]
    for line in Path(path).read_text(errors='replace').splitlines():
        if '[perf-tv]' in line:
            fields=dict(re.findall(r'(\w+)=([^ ]+)',line))
            if not re.fullmatch('[a-z-]+(?:\+glass)?',fields.get('screen','')):continue
            row={'screen':fields['screen']}
            try:
                for k in ('frames','p50_ms','p95_ms','max_ms','over33','uploads_pf','text_pf','blur_pf','glass_pf'):
                    v=float(fields[k]);assert math.isfinite(v) and v>=0;row[k]=v
                if row['frames']<1 or row['over33']>row['frames']:continue
            except (KeyError,ValueError,AssertionError):continue
            windows.append(row)
        elif '[qd]' in line:
            values=dict(re.findall(r'\b(ev|bomb|upd|clr|des|aux|swap)=([0-9.]+)',line));m=re.search(r'\[qd\] ([0-9.]+)ms',line)
            if m and float(m[1])>=100:stalls.append({'frame_ms':float(m[1]),**{k:float(v) for k,v in values.items()}})
        elif '[input]' in line:
            m=re.search(r'keys=(\d+) wait p50=(\d+) p95=(\d+) max=(\d+) ms to-swap p50=(\d+) p95=(\d+) max=(\d+)',line)
            if m:input_windows.append(dict(zip(('keys','wait_p50','wait_p95','wait_max','handoff_p50','handoff_p95','handoff_max'),map(int,m.groups()))))
    report={'schema':1,'origin':'historical-window-import','source_sha256':digest(Path(path).read_bytes()),'windows':windows,'stalls':stalls,'input_windows':input_windows,'limitation':'Window percentiles cannot produce an overall percentile; CPU work counters do not measure GPU execution.'}
    write_json(output,report);return {'windows':len(windows),'stalls':len(stalls),'output':str(output)}

def suite(tv,output,variant,seconds=12,cycles=1,overall_deadline=None):
    if variant=='baseline' or variant not in VARIANTS or not 1<=cycles<=3:raise LabError('Choose one candidate; bounded 1..3 cycles')
    output=Path(output)
    if output.exists():raise LabError('Use a fresh evidence directory')
    output.mkdir(parents=True);summary=[];deadline=time.monotonic()+cycles*len(SCENES)*3*(seconds+25)
    if overall_deadline is not None:deadline=min(deadline,overall_deadline)
    for cycle in range(cycles):
        for scene in SCENES:
            samples=[]
            for role,mode in [('before','baseline'),('candidate',variant),('after','baseline')]:
                if time.monotonic()>deadline:raise LabError('Suite time budget exceeded')
                file=output/f'{cycle}-{scene}-{role}.json';samples.append(tv.test(scene,mode,seconds,file,min(seconds+30,max(1,deadline-time.monotonic()))))
                if samples[-1]['status']!='done':raise LabError('Invalid scene; suite stopped, partial evidence retained')
            result=compare(*samples);result.update(scene=scene,cycle=cycle,candidate=variant);summary.append(result);write_json(output/'summary.json',summary)
            if result['verdict'] in ('invalid','rejected','inconclusive'):return {'stopped':True,'results':summary}
    return {'stopped':False,'results':summary,'auto_enabled':False}

def main(argv=None):
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--state',type=Path,default=DEFAULT_STATE)
    sub=ap.add_subparsers(dest='command',required=True)
    sub.add_parser('init')
    p=sub.add_parser('doctor');p.add_argument('--tv',required=True)
    p=sub.add_parser('run');p.add_argument('--tv',required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--variant',choices=VARIANTS[1:],required=True);p.add_argument('--seconds',type=int,default=12);p.add_argument('--cycles',type=int,default=1)
    p=sub.add_parser('import-log');p.add_argument('log',type=Path);p.add_argument('output',type=Path)
    p=sub.add_parser('compare');p.add_argument('before');p.add_argument('candidate');p.add_argument('after')
    p=sub.add_parser('prepare');p.add_argument('--library',type=Path,required=True);p.add_argument('--validation',type=Path,required=True);p.add_argument('--sequence',type=int,required=True)
    p=sub.add_parser('approve');p.add_argument('--sequence',type=int,required=True);p.add_argument('--confirm',required=True)
    p=sub.add_parser('publish');p.add_argument('--sequence',type=int,required=True)
    p=sub.add_parser('command');p.add_argument('--tv',required=True);p.add_argument('--action',choices=('configure','check','activate','rollback','disable'),required=True);p.add_argument('--server');p.add_argument('--sequence',type=int)
    p=sub.add_parser('watch');p.add_argument('--tv',required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--variant',choices=VARIANTS[1:],required=True);p.add_argument('--seconds',type=int,default=12);p.add_argument('--cycles',type=int,default=1);p.add_argument('--minutes',type=int,default=15);p.add_argument('--sdb-device')
    p=sub.add_parser('restart-debug');p.add_argument('--sdb-device',required=True)
    p=sub.add_parser('serve');p.add_argument('--bind',required=True);p.add_argument('--port',type=int,default=8765)
    a=ap.parse_args(argv)
    try:
        if a.command=='init':result={'state':str(init_state(a.state)),'status':'unpaired; no deployment'}
        elif a.command=='doctor':
            tv=TV(a.tv);state=tv.state();result={'runtime_controls':True,'automation':tv.auto_state(),'updates':tv.request('/perf/update/state'),'optimisations':{k:state[k] for k in ('gif','index','cull')}}
        elif a.command=='run':result=suite(TV(a.tv),a.output,a.variant,a.seconds,a.cycles)
        elif a.command=='import-log':result=collect_log(a.log,a.output)
        elif a.command=='compare':result=compare(load(a.before),load(a.candidate),load(a.after))
        elif a.command=='prepare':result=prepare(a.state,a.library,a.validation,a.sequence)
        elif a.command=='approve':result=approve(a.state,a.sequence,a.confirm)
        elif a.command=='publish':result=publish(a.state,a.sequence)
        elif a.command=='command':result=signed_command(a.state,TV(a.tv),a.action,a.server,a.sequence)
        elif a.command=='restart-debug':result=sdb_restart(a.sdb_device)
        elif a.command=='watch':result=watch(TV(a.tv),a.output,a.variant,a.seconds,a.cycles,a.minutes,a.sdb_device)
        elif a.command=='serve':serve(a.state,a.bind,a.port);return 0
        print(json.dumps(result,indent=2,allow_nan=False));return 0
    except (LabError,OSError,ValueError,KeyError) as e:print('samsung-lab: '+str(e),file=sys.stderr);return 2
if __name__=='__main__':raise SystemExit(main())
