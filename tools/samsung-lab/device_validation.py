#!/usr/bin/env python3
"""Validate the approved bootstrap and collect bounded on-device acceptance evidence.
No source edits, native publication/activation, uninstall, data clear or Git writes.
"""
from __future__ import annotations
import argparse, json, re, shutil, subprocess, time, zipfile, os
import xml.etree.ElementTree as ET
from pathlib import Path
import lab

APPROVED_TPK_SHA='55de5b8d590031b1063756a00ec64903bb0c205e3fbfc340d6cd4188afd21a46'
APPROVED_CORE_SHA='9d75f54e477b8034e75d803ed57993412405f6beb65e1577fde8c120a935ed28'
APPROVED_KEY_SHA='8af20669a379a10faa432f3aaec05f5656c92186e4d24da3caa7406e12456a4e'
DEFAULT_TPK=lab.DEFAULT_STATE/'NuvioPlus-debug-s90c-lab-bootstrap-tizen8.tpk'

def bundle(path):
    raw=Path(path).read_bytes()
    if lab.digest(raw)!=APPROVED_TPK_SHA:raise lab.LabError('Package differs from the explicitly approved bootstrap')
    with zipfile.ZipFile(path) as z:
        m=ET.fromstring(z.read('tizen-manifest.xml'));ns={'t':'http://tizen.org/ns/packages'}
        app=m.find('t:ui-application',ns)
        if m.attrib['package']!=lab.PACKAGE or app is None or app.attrib['appid']!=lab.PACKAGE or app.find('t:label',ns).text!='Nuvio+ Debug':raise lab.LabError('Debug identity mismatch')
        native=z.read('lib/libnuvio.so')
        if lab.digest(native)!=APPROVED_CORE_SHA:raise lab.LabError('Approved core mismatch')
        lab.elf_info(native)
    return dict(schema=1,package_id=lab.PACKAGE,package_sha256=APPROVED_TPK_SHA,core_sha256=APPROVED_CORE_SHA,key_fingerprint=APPROVED_KEY_SHA,bytes=len(raw))

def approval(root):
    value=lab.load(Path(root)/'bootstrap-approval.json')
    if value.get('package_sha256')!=APPROVED_TPK_SHA or value.get('scope')!='install-exact-debug-bootstrap' or value.get('user_approved') is not True:
        raise lab.LabError('Matching bootstrap approval receipt required')
    return value

def install(root,package,serial,output):
    identity=bundle(package);approval(root)
    if not re.fullmatch('[A-Za-z0-9_.:]+',serial) or serial.startswith('-'):raise lab.LabError('Invalid SDB serial')
    sdb=shutil.which('sdb')
    if not sdb:raise lab.LabError('SDB is not available')
    state=subprocess.run([sdb,'-s',serial,'get-state'],capture_output=True,timeout=15)
    if state.returncode or state.stdout.decode(errors='replace').strip()!='device':raise lab.LabError('Selected SDB device is not connected')
    out=Path(output)
    if out.exists():raise lab.LabError('Choose a fresh installation evidence directory')
    out.mkdir(parents=True)
    record=dict(identity,status='installation-requested',started_utc=int(time.time()),uninstall=False,data_clear=False)
    lab.write_json(out/'installation.json',record)
    try:
        result=subprocess.run([sdb,'-s',serial,'install',str(Path(package).resolve())],capture_output=True,timeout=240)
        # Never silently retry, uninstall, overwrite data, or treat exit 0 alone
        # as a successful TV package-manager result.
        backend=result.stdout+result.stderr
        log=out/'sdb-install.log';lab.atomic(log,backend[:1024*1024],private=True)
        text=backend.decode(errors='replace').lower()
        success=result.returncode==0 and 'install completed' in text and not re.search(r'failed|error|ret:\s*[-1-9]',text)
        record.update(status='installed-awaiting-device-verification' if success else 'installation-unconfirmed',exit_code=result.returncode,finished_utc=int(time.time()),backend_log='sdb-install.log')
        failed=re.search(r'install failed\[([^]\r\n]+)\]',text)
        if failed:record['package_manager_failure']=failed.group(1)
        lab.write_json(out/'installation.json',record)
        if not success:raise lab.LabError('TV installation was not confirmed; no automatic retry or uninstall')
        return record
    except (OSError,subprocess.TimeoutExpired):
        record.update(status='installation-unconfirmed',finished_utc=int(time.time()))
        lab.write_json(out/'installation.json',record);raise lab.LabError('SDB installation interrupted/timed out; inspect TV before retrying')

def identity(tv):
    controls=tv.state();auto=tv.auto_state();host=tv.request('/perf/update/state')
    if host.get('contract')!=lab.CONTRACT or host.get('package_id')!=lab.PACKAGE or host.get('key_fingerprint')!=APPROVED_KEY_SHA:
        raise lab.LabError('TV host/native pairing differs from approved bootstrap')
    if host.get('error') or host.get('restart_requested') or auto.get('status') in ('requested','warmup','measuring'):
        raise lab.LabError('TV is busy, restarting or reporting a host error')
    # Explicit fields only; no CSRF token, URL, account or raw log persistence.
    return {'schema':1,'contract':lab.CONTRACT,'package_id':lab.PACKAGE,'boot':auto['boot'],
            'key_fingerprint':host['key_fingerprint'],'selected_sequence':host.get('sequence'),
            'known_good_sequence':host.get('known_good'),'staged_sequence':host.get('staged'),
            'host_status':host.get('status'),'controls':{k:controls[k] for k in ('diag','gif','index','cull')}}

def baseline(tv,output,seconds=12):
    if not 5<=seconds<=60:raise lab.LabError('Acceptance duration must be 5..60 seconds')
    before=identity(tv);out=Path(output)
    if out.exists():raise lab.LabError('Choose a fresh acceptance evidence directory')
    out.mkdir(parents=True);lab.write_json(out/'identity-before.json',before)
    result={'schema':1,'origin':'device-acceptance','status':'running','scenes':[],
            'update_mechanism':'pending','crash_recovery':'pending','visual_review':'pending',
            'adaptive_optimisation_allowed':False,'source_fix_deployment_allowed':False}
    lab.write_json(out/'acceptance.json',result)
    try:
        for scene in lab.SCENES:
            r=tv.test(scene,'baseline',seconds,out/(scene+'.json'),deadline=seconds+30)
            if r['status']!='done' or r['boot']!=before['boot']:raise lab.LabError('Invalid baseline or device restarted')
            if r['variant']!='baseline' or r['scene']!=scene:raise lab.LabError('Unexpected device recipe')
            result['scenes'].append({'scene':scene,'metrics':r['metrics'],'findings':r['findings'],'evidence_gaps':r['evidence_gaps']})
            lab.write_json(out/'acceptance.json',result)
        after=identity(tv);lab.write_json(out/'identity-after.json',after)
        if after['boot']!=before['boot'] or after['controls']!=before['controls'] or after['selected_sequence']!=before['selected_sequence']:
            raise lab.LabError('Device identity or runtime controls were not preserved')
        result['status']='baseline-collection-passed';result['runtime_controls_restored']=True
        return result
    except lab.LabError:
        result['status']='incomplete';raise
    finally:
        lab.write_json(out/'acceptance.json',result)

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--state',type=Path,default=lab.DEFAULT_STATE)
    sub=p.add_subparsers(dest='action',required=True)
    x=sub.add_parser('verify-package');x.add_argument('--package',type=Path,default=DEFAULT_TPK)
    x=sub.add_parser('install-bootstrap');x.add_argument('--package',type=Path,default=DEFAULT_TPK);x.add_argument('--sdb-device',required=True);x.add_argument('--output',type=Path,required=True)
    x=sub.add_parser('probe');x.add_argument('--tv',required=True)
    x=sub.add_parser('baseline');x.add_argument('--tv',required=True);x.add_argument('--seconds',type=int,default=12);x.add_argument('--output',type=Path,required=True)
    a=p.parse_args()
    try:
        if a.action=='verify-package':r=bundle(a.package)
        elif a.action=='install-bootstrap':r=install(a.state,a.package,a.sdb_device,a.output)
        elif a.action=='probe':r=identity(lab.TV(a.tv))
        else:r=baseline(lab.TV(a.tv),a.output,a.seconds)
        print(json.dumps(r,indent=2,allow_nan=False));return 0
    except (lab.LabError,OSError,ValueError,KeyError) as e:print('device-validation: '+str(e),file=__import__('sys').stderr);return 2
if __name__=='__main__':raise SystemExit(main())
