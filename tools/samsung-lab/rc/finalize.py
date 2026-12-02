#!/usr/bin/env python3
"""Package review artifacts only. Does not build, sign, install or publish."""
from pathlib import Path
import difflib,hashlib,json,re,sys,zipfile
import xml.etree.ElementTree as ET
r,b,out=map(Path,sys.argv[1:4]);out.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
assert not list((r/'src').glob('s90*'))
for path in (r/'src').rglob('*'):
 if path.suffix in ('.c','.h','.inc'):
  assert not re.search(r'\b(S90_CALL|S90_VOID|S90_SCOPE|s90_feature|s90_auto_|NV_LAB_PROFILE_RING|nv_lab_egl_open)\b',path.read_text()),path
package=out/'NuvioPlus-Debug-1.0.15-rc1.tpk';core=out/'libnuvio-rc1-arm.so'
with zipfile.ZipFile(package) as z:
 assert z.read('lib/libnuvio.so')==core.read_bytes()
 assert z.read('bin/NuvioTpk.dll')==(r/'tizen-tpk/NuvioTpk/bin/Release/net6.0-tizen8.0/NuvioTpk.dll').read_bytes()
 assert not any(n.endswith('.pdb') for n in z.namelist())
 manifest=ET.fromstring(z.read('tizen-manifest.xml'));assert manifest.get('version')=='1.0.15';assert manifest.get('package')=='NuvioDbg01.NuvioPlusDebug'
 old=b/'tizen-tpk/NuvioTpk/bin/Release/net6.0-tizen8.0/NuvioDbg01.NuvioPlusDebug-1.0.14.tpk'
 with zipfile.ZipFile(old) as previous:
  resources=[n for n in previous.namelist() if (n.startswith('res/') or n.startswith('shared/res/')) and not n.endswith('/')]
  assert all(previous.read(n)==z.read(n) for n in resources)
 preserved=['src/progresso.c','src/syncprog.c','src/bnaccount.c','src/sync.c','src/ajustes.c','src/ajustes_better.inc','src/jpegrapido.c','src/perfiltv.c']
 for p in preserved:assert (r/p).read_bytes()==(b/p).read_bytes(),p
files={}
for name in ['src','assets','deploy/app','tools','tests']:
 for p in (r/name).rglob('*'):
  if p.is_file() and not any(x in ['__pycache__','.git','bin','obj','node_modules'] for x in p.relative_to(r).parts) and p.suffix not in ['.so','.dll','.pdb','.tpk','.pyc']:
   files[str(p.relative_to(r))]=p
for name in ['Program.cs','Apps.cs','Video.cs','VideoWindowMetrics.cs','Carga.cs','DebugUpdates.cs','Voz.cs','Texto.cs','PerfDebugPublic.der']:
 p=r/'tizen-tpk'/name;files[str(p.relative_to(r))]=p
for name in ['NuvioTpk.csproj','tizen-manifest.xml']:
 p=r/'tizen-tpk/NuvioTpk'/name;files[str(p.relative_to(r))]=p
source=out/'NuvioPlus-Debug-rc1-source.zip'
with zipfile.ZipFile(source,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
 for name,p in sorted(files.items()):z.write(p,name)
patch=[]
# Focused source patch against the frozen optimized native-next snapshot.
names=set()
for root in [r,b]:
 for folder in ['src','tizen-tpk']:
  for p in (root/folder).rglob('*'):
   if p.is_file() and p.suffix in ['.c','.h','.inc','.cs','.csproj','.xml'] and not any(x in ['bin','obj','res','lib'] for x in p.relative_to(root).parts):names.add(p.relative_to(root))
for name in sorted(names):
 old=(b/name).read_text() if (b/name).exists() else '';new=(r/name).read_text() if (r/name).exists() else ''
 if old!=new:patch.extend(difflib.unified_diff(old.splitlines(True),new.splitlines(True),fromfile='a/'+str(name),tofile='b/'+str(name)))
(out/'rendering-rc1.patch').write_text(''.join(patch))
manifest={'schema':1,'candidate':'Nuvio+ Debug 1.0.15 RC1','date':'2026-12-02','package_id':'NuvioDbg01.NuvioPlusDebug','platform':'Samsung API11 host / ARMv7 softfp native core','approval_state':'review-only; regression exceptions remain','production_ready':False,'tv_contacted':False,'installed':False,'committed':False,'pushed':False,'released':False,'direct_egl':False,'target_ring':False,'diagnostic_automation_in_package':False,'debug_update_bridge':True,'debug_symbols':False,'identical_resource_files':len(resources),'preserved_sources':{p:sha(r/p) for p in preserved},'source_files':{n:sha(p) for n,p in sorted(files.items())},'artifacts':{p.name:{'sha256':sha(p),'bytes':p.stat().st_size} for p in [package,core,source,out/'rendering-rc1.patch']}}
(out/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
(out/'SHA256SUMS').write_text(''.join(v['sha256']+'  '+k+'\n' for k,v in manifest['artifacts'].items()))
print('Review artifacts finalized:',len(files),'source/resource/fixture files;',len(resources),'identical packaged resources.')
