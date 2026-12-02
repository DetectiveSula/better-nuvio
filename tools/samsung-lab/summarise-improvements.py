#!/usr/bin/env python3
"""Assemble local benchmark/build evidence. Never publish or contact a device."""
from pathlib import Path
import difflib
import hashlib
import json
import math
import statistics
import sys
import zipfile
import lab

tree, base, output = map(Path, sys.argv[1:4])
def sha(data): return hashlib.sha256(data).hexdigest()
def rows(name):
    return [json.loads(s) for s in (output/name).read_text().splitlines() if s.startswith('{')]
def med(xs): return statistics.median(xs)
def timing(xs):
    samples = sorted(v for r in xs for v in r['cpu_frame_ms'])
    return {'repetitions':len(xs), 'frames':sum(r['frames'] for r in xs),
            'median_drained_batch_ms_per_frame':med(r['complete_total_ms']/r['frames'] for r in xs),
            'median_cpu_submit_ms_per_frame':med(r['submit_total_ms']/r['frames'] for r in xs),
            'cpu_frame_p50_ms':samples[math.ceil(len(samples)*.50)-1],
            'cpu_frame_p95_ms':samples[math.ceil(len(samples)*.95)-1],
            'draws_per_frame':xs[0]['draws']/xs[0]['frames'],
            'clears_per_frame':xs[0]['clears']/xs[0]['frames'],
            'queries_per_frame':xs[0]['queries']/xs[0]['frames'],
            'fbo_binds_per_frame':xs[0]['fbo_binds']/xs[0]['frames'],
            'texture_allocations_per_frame':xs[0]['texture_allocations_during_frames']/xs[0]['frames']}

ring, clear, outline = rows('ring-benchmark.jsonl'), rows('clear-benchmark.jsonl'), rows('outline-final.jsonl')
assert len(ring)==len(clear)==10 and len(outline)==40
result={'schema':1,'environment':'Apple M5, macOS desktop OpenGL; saturated offscreen 1920x1080; no TV',
        'method':'five alternating-order paired batches, 240 measured frames each, warmup, GPU drain at batch end; CPU submission samples are not GPU timestamps or presented frames',
        'tv_contacted':False,'new_tpk':False,'deployed':False,'direct_egl_enabled':False,
        'ring':{},'clear':{},'outlines':{}}
for label,data,variants in [('ring',ring,(0,1)),('clear',clear,(0,2))]:
    for v in variants:
        xs=[r for r in data if r['variant']==v];assert len(xs)==5
        summary=timing(xs)
        summary.update(target_bytes=xs[0]['target_bytes'],
                       median_allocation_ms=med(r['allocation_ms'] for r in xs),
                       median_process_peak_rss_bytes=med(r['process_peak_rss_bytes'] for r in xs),
                       allocation_count=xs[0]['target_allocations'])
        result[label]['baseline' if v==0 else 'candidate']=summary
result['ring']['decision']='not enabled: no repeatable local gain; +7372800 target bytes; workload unchanged'
result['clear']['decision']='integrated: exactly one redundant full-target clear omitted in eligible profile frames; no added resources'
for kind in [0,3,2,4]:
    values={}
    for cached in [0,1]:
        xs=[r for r in outline if r['scene']==kind and r['cached']==cached];assert len(xs)==5
        values['cached' if cached else 'baseline']=timing(xs)
        if cached:values['retained_mask_bytes']=xs[0]['retained_bytes']
    if kind in [2,4]:
        for name in ['draws_per_frame','clears_per_frame','queries_per_frame','fbo_binds_per_frame','texture_allocations_per_frame']:
            assert values['baseline'][name]==values['cached'][name],(kind,name,values)
        values['admission']='original drawing path; no GPU cache churn for moving/unsupported state'
    result['outlines'][str(kind)]=values
assert result['outlines']['0']['cached']['draws_per_frame']==2
assert result['outlines']['0']['cached']['texture_allocations_per_frame']==0
for pair in range(5):
    a=next(r for r in outline if r['scene']==0 and r['pair']==pair and not r['cached'])
    b=next(r for r in outline if r['scene']==0 and r['pair']==pair and r['cached'])
    assert b['complete_total_ms']<a['complete_total_ms']*.8

checks={'regression.log':'PASS: 30 debug-host checks','gif-sanitizers.log':'nine decoded frames and delays identical',
        'index-sanitizers.log':'PASS: nonblocking index lookup','outline-policy-sanitizers.log':'PASS: actual outline reuse',
        'outline-ubsan.log':'PASS: outline cache invalidates','clipping-pixels.log':'scene=video-hole saved_calls=',
        'clear-pixels.log':'PASS: video-hole','gif-decoder.log':'gif: tudo ok','gif-collection.log':'gifcolecao: tudo ok',
        'webp-sanitizers.log':'gifwebp: tudo ok'}
for name,marker in checks.items():
    text=(output/name).read_text();assert marker in text,name
    assert 'ERROR: AddressSanitizer' not in text and 'runtime error:' not in text,name
assert not (output/'outline-ubsan.stderr').read_text().strip()
assert 'Ran 23 tests' in (output/'regression.log').read_text()
result['local_checks']={name:sha((output/name).read_bytes()) for name in checks}
result['sanitizer_boundary']='ASan/UBSan native policy, decoder, index, automation and HTTP; actual OpenGL outline path UBSan. Graphical ASan binary aborted before application output; not marked passed.'
result['device_validation']='not performed; S90C GPU/frame-pacing/input/video behaviour and historical stall attribution remain unverified'

patch=[];changed=[]
for p in sorted((tree/'src').iterdir()):
    relative='src/'+p.name
    if p.is_file() and (base/relative).exists() and p.read_bytes()!=(base/relative).read_bytes():
        changed.append(relative)
        patch.extend(difflib.unified_diff((base/relative).read_text().splitlines(True),p.read_text().splitlines(True),fromfile='a/'+relative,tofile='b/'+relative))
(output/'improvements.patch').write_text(''.join(patch))
library=tree/'build/tpk/libnuvio.so';data=library.read_bytes();info=lab.elf_info(data)
(output/'libnuvio-s90c-local-optimised-arm.so').write_bytes(data)
manifest={'schema':1,'base':'frozen installed Debug bootstrap','base_native_sha256':sha((base/'build/tpk/libnuvio.so').read_bytes()),
          'candidate':info,'source_files':{f:{'before':sha((base/f).read_bytes()),'after':sha((tree/f).read_bytes())} for f in changed},
          'published':False,'deployed':False,'tpk_generated':False,'direct_egl_enabled':False,'profile_ring_enabled':False,
          'approval_for_deployment':False,'source_reproduction':'exact; see reproducibility.log'}
(output/'build-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
(output/'benchmark-summary.json').write_text(json.dumps(result,indent=2)+'\n')
with zipfile.ZipFile(output/'optimised-debug-source-changes.zip','w',zipfile.ZIP_DEFLATED) as archive:
    for f in changed:archive.write(tree/f,f)
    for f in ['improvements.patch','build-manifest.json','benchmark-summary.json']:archive.write(output/f,f)
    for f in ['apply-improvements.py','device/s90_auto.c']:archive.write(Path(__file__).parent/f,'tools/samsung-lab/'+f)
print(json.dumps({'library_sha256':info['sha256'],'bytes':len(data),'source_files':len(changed),'summary':str(output/'benchmark-summary.json')}))
