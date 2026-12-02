#!/usr/bin/env python3
"""Consolidate the frozen optimized Debug tree into a quiet API11 candidate.
Only disposable trees are accepted. No network, signing, publication or TV use.
"""
from pathlib import Path
import argparse
import hashlib
import json
import re

p=argparse.ArgumentParser();p.add_argument('tree',type=Path);p.add_argument('--unified',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
root=a.tree.resolve();assert not any((d/'.git').exists() for d in (root,*root.parents))
assert (root/'src/s90_auto.c').exists(), 'Expected frozen optimized Debug base'
before={}
def edit(name,fn):
 path=root/name;old=path.read_text();before[name]=hashlib.sha256(path.read_bytes()).hexdigest();new=fn(old);path.write_text(new)
def replace(s,old,new):
 assert s.count(old)==1,(old[:100],s.count(old));return s.replace(old,new)
def masked(s):
 # Keep punctuation outside C/C# strings/comments for balanced call parsing.
 return re.sub(r'//[^\n]*|/\*[\s\S]*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'',lambda m:' '*len(m[0]),s)
def close(s,start,left='(',right=')'):
 m=masked(s);depth=0
 for i in range(start,len(m)):
  if m[i]==left:depth+=1
  elif m[i]==right:
   depth-=1
   if not depth:return i
 raise AssertionError('Unbalanced source')
def remove_blocks(s,predicate):
 lines=s.splitlines(True);out=[];i=0
 while i<len(lines):
  if re.match(r'^\s*#\s*(if|ifdef|ifndef)\b',lines[i]):
   depth=1;j=i+1
   while depth:
    if re.match(r'^\s*#\s*(if|ifdef|ifndef)\b',lines[j]):depth+=1
    elif re.match(r'^\s*#\s*endif\b',lines[j]):depth-=1
    j+=1
   block=''.join(lines[i:j])
   if predicate(lines[i].strip(),block):i=j;continue
  out.append(lines[i]);i+=1
 return ''.join(out)
def unwrap(s):
 for name in ['S90_CALL','S90_VOID','S90_SCOPE']:
  while True:
   match=re.search(r'\b'+name+r'\s*\(',masked(s))
   if not match:break
   start=s.index('(',match.start());end=close(s,start)
   if name=='S90_SCOPE':value='((void)0)'
   else:
    body=masked(s[start+1:end]);depth=0;comma=None
    for i,c in enumerate(body):
     if c in '([{':depth+=1
     elif c in ')]}':depth-=1
     elif c==',' and not depth:comma=i;break
    assert comma is not None
    value='('+s[start+2+comma:end].strip()+')'
   s=s[:match.start()]+value+s[end+1:]
 s=re.sub(r'^.*#include "s90c_probe.h".*\n','',s,flags=re.M)
 return s

# Promote preparation/index/culling to normal code; no runtime experiment flags.
prep=(root/'src/s90_gifprep.inc').read_text()
prep=prep.replace('/* NV_TPK40: debug experiment only.','/* Native animation preparation:')
prep=prep.replace('defined(NV_TPK) && defined(NV_SEM_ATUALIZACAO) && !defined(NV_TPK40)','defined(NV_TPK) && !defined(NV_TPK40)')
prep=prep.replace('#include "s90_lab.h"\n','').replace(' && s90_feature(S90_GIF_PREP)','')
prep=prep.replace('S90Prepared','GifPrepared')
prep=prep.replace(' if(!s90_feature(S90_GIF_PREP))return -2;\n','')
for old,new in [('s90_gif_poll','gif_prepare_poll'),('s90_gif_take','gif_prepare_take'),('s90_gif_cancel','gif_prepare_cancel')]:prep=prep.replace(old,new)
(root/'src/gif_prepare.inc').write_text(prep)
for name in ['src/gif.c','src/gif.h','src/home.c']:
 def promote(s):
  for old,new in [('s90_gifprep.inc','gif_prepare.inc'),('s90_gif_poll','gif_prepare_poll'),('s90_gif_take','gif_prepare_take'),('s90_gif_cancel','gif_prepare_cancel'),('gif_preparar_debug','gif_preparar')]:s=s.replace(old,new)
  return s
 edit(name,promote)
edit('src/cachearte.c',lambda s:s.replace('s90_cache_file','cachearte_nativo_arquivo').replace('/* NV_TPK40: isolated debug lookup preserves the original >512-byte check. */','/* Nonblocking render-side file-size lookup. -1 means pending, not absent. */').replace('#if defined(NV_TPK) && defined(NV_SEM_ATUALIZACAO) && !defined(NV_TPK40)\nint cachearte_nativo_arquivo','int cachearte_nativo_arquivo').replace('return ok;\n}\n#endif\nlong cachearte_nativo_indice_bytes','return ok;\n}\nlong cachearte_nativo_indice_bytes'))
edit('src/cachearte.h',lambda s:replace(s,'int cachearte_nativo_indice_tem(const char *path);','int cachearte_nativo_indice_tem(const char *path);\n/* -1 pending/busy; 0 absent/too small; 1 indexed size >512 bytes. */\nint cachearte_nativo_arquivo(const char *path);'))
def texture(s):
 s=s.replace('#include "s90_auto.h"\n','').replace('s90_cache_file','cachearte_nativo_arquivo')
 s=replace(s,'  if(s90_feature(S90_FILE_INDEX)) {','  {')
 old='''  } else {
  f = S90_CALL("tex_cache.c:fopen",fopen(local, "rb"));
  if (f) { S90_CALL("tex_cache.c:fseek",fseek(f, 0, SEEK_END)); n = S90_CALL("tex_cache.c:ftell",ftell(f)); S90_CALL("tex_cache.c:fclose",fclose(f)); }
  }
  // Mesmo piso de garantirLocal: abaixo disso e pagina de erro, nao arquivo.
  if (n > 512) return local;'''
 s=replace(s,old,'  }')
 # The declarations belong to tex_arquivo only, not the decoder workers.
 start=s.index('const char *tex_arquivo(');end=s.index('\nvoid ',start);chunk=s[start:end]
 chunk=chunk.replace('  FILE *f;\n  long n = 0;\n','');s=s[:start]+chunk+s[end:]
 s=re.sub(r'^.*s90_auto_art\([^\n]*\n','',s,flags=re.M)
 return s
edit('src/tex_cache.c',texture)
def graphics(s):
 s=replace(s,'if(s90_feature(S90_CLIPPED_DRAW) && !giroOn','if(!giroOn')
 s=replace(s,'fillGpuArea(r,subAtual)==0.0) s90_saved_draw();','fillGpuArea(r,subAtual)==0.0) { /* Wholly clipped: no fragment can reach the target. */ }')
 return s
edit('src/gfx.c',graphics)

# Strip automation hooks while restoring the real profile lifecycle unchanged.
for name in ['src/app.c','src/perfilsel.c']:
 before[name]=hashlib.sha256((root/name).read_bytes()).hexdigest()
 (root/name).write_bytes((a.unified/name).read_bytes())
def main(s):
 s=remove_blocks(s,lambda directive,body:('s90_auto_running' in body or 'unsigned qhash' in body) and '!defined(NV_TPK40)' in directive)
 s=remove_blocks(s,lambda directive,body:directive=='#if defined(NV_TPK) && defined(NV_SEM_ATUALIZACAO)' and ('render_work_add' in body or '#include "renderwork.h"' in body))
 s=s.replace('    s90_auto_scene_tick(dt,agora);\n','')
 s=re.sub(r'^.*s90_auto_key_(wait|handoff)\([^\n]*\n','',s,flags=re.M)
 s=re.sub(r'^.*s90_(timeline|frame_begin|frame_end)\([^\n]*\n','',s,flags=re.M)
 begin=s.index('static void perfTvFrame(');brace=s.index('{',begin);end=close(s,brace,'{','}')
 s=s[:brace]+'{ (void)now; (void)ms; /* No forced frame profiler in RC. */ }'+s[end+1:]
 s=replace(s,'      rastroQuadros = 1;   // debug .tpk: the per-frame trace is the point of the build','      rastroQuadros = 0;   // RC keeps only bounded slow-frame/error reporting.')
 # Per-frame fill dump is an experiment, not the quality governor below it.
 start=s.index('    if (rastroQuadros && dtms > NV_RASTRO_MS) {');brace=s.index('{',start);end=close(s,brace,'{','}')
 s=s[:start]+s[end+1:]
 start=s.index('// REMOTE LATENCY (.tpk).');end=s.index('\n#endif',start)
 s=s[:start]+'''// Preserve remote event delivery; report only exceptional queued input.
static void entradaTecla(Uint32 quando) {
  static Uint32 lastWarning;
  Uint32 now=SDL_GetTicks();
  if(quando && quando<=now && now-quando>=250u &&
     (!lastWarning || (Uint32)(now-lastWarning)>=30000u)) {
    lastWarning=now;
    fprintf(stderr,"[input-warning] queue_ms=%u\\n",now-quando);
  }
}
static void entradaTroca(void) {}
'''+s[end:]
 start=s.index('        if (fo || lenta || forcaFill || getenv("NUVIO_FILL_MODOS")) {');brace=s.index('{',start);end=close(s,brace,'{','}')
 s=s[:start]+s[end+1:]
 anchor='    perfTvFrame(agora, dtms);'
 s=replace(s,anchor,anchor+'''
    { static Uint32 lastWarning;
      if(dtms>=250.0 && (!lastWarning || (Uint32)(agora-lastWarning)>=30000u)) {
        lastWarning=agora;
        fprintf(stderr,"[render-warning] frame_ms=%.1f draw_ms=%.1f update_ms=%.1f handoff_ms=%.1f\\n",dtms,fDes,fUpd,fSwap);
      }
    }''')
 return s
edit('src/main.c',main)
def handoff(s):
 s=remove_blocks(s,lambda directive,body:'handoffWake' in body and 'NV_SEM_ATUALIZACAO' in directive)
 s=s.replace('  if(s90_control_hold() && SDL_HasEvent(SDL_KEYDOWN))s90_cancel_hold();\n','').replace('  if (appEsperando && s90_control_hold()) { pthread_mutex_unlock(&trava); return 0; }\n','')
 s=s.replace('  if(apertou){s90_cancel_hold();s90_auto_cancel(1);}\n','')
 s=remove_blocks(s,lambda directive,body:'NV_SEM_ATUALIZACAO' in directive and '[s90c-egl]' in body)
 start=s.index('// CPU clocks only, no GPU timer queries.')
 end=s.index('\nvoid *tpk_gl_corrente(',start)
 s=s[:start]+'''// Preserve the established exclusive EGL handoff; no profiling clocks.
void tpk_gl_trocar(void) {
  eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
  appEsperaVez(1);
  eglMakeCurrent(dpy, sup, sup, ctx);
}
'''+s[end:]
 return s
edit('src/tpk.c',handoff)

# Keep the authenticated/signed update bridge, not the diagnostic web UI.
http=(root/'src/s90_http.inc').read_text()
start=http.index('static const char LAB_PAGE[]');end=http.index('static int s90_http(',start)
http=http[:start]+http[end:]
http=http.replace('#include "s90_lab.h"\n','').replace('#include "s90_auto.h"\n','').replace('s90_debug_bridge.h','debug_update_bridge.h').replace('s90_http','debug_update_http')
http=re.sub(r'^.*!strcmp\(path,"/perf"\).*\n','',http,flags=re.M)
http=re.sub(r'^.*!strcmp\(path,"/perf/auto/state"\).*\n','',http,flags=re.M)
start=http.index(' if(!strcmp(method,"GET")&&!strncmp(path,"/perf/auto/report?run=",22))');end=http.index(' if(!strcmp(method,"GET")&&!strcmp(path,"/perf/update/state"))',start)
http=http[:start]+http[end:]
http=replace(http,'s90_state(state,sizeof state);','snprintf(state,sizeof state,"{\\"mode\\":\\"release-candidate\\",\\"diagnostics\\":false}");')
old='(!strcmp(path,"/perf/control")||!strcmp(path,"/perf/auto/start")||!strcmp(path,"/perf/auto/cancel")||!strcmp(path,"/perf/update/command"))'
http=replace(http,old,'!strcmp(path,"/perf/update/command")')
start=http.index('  int ok=0;');end=http.index('  if(!ok)goto reject;',start)
http=http[:start]+'  int ok=debug_update_queue(body);\n'+http[end:]
http=http.replace('s90_host_state','debug_update_state')
(root/'src/debug_update_http.inc').write_text(http)
edit('src/logrede.c',lambda s:s.replace('s90_http.inc','debug_update_http.inc').replace('s90_http(','debug_update_http('))
for ext in ['c','h']:
 s=(root/('src/s90_debug_bridge.'+ext)).read_text().replace('s90_debug_bridge.h','debug_update_bridge.h').replace('S90_DEBUG_BRIDGE_H','DEBUG_UPDATE_BRIDGE_H').replace('s90_host_queue','debug_update_queue').replace('s90_host_state','debug_update_state')
 (root/('src/debug_update_bridge.'+ext)).write_text(s)

# Remove CPU probes and the session experiment machinery, including arrays/UI.
for path in (root/'src').rglob('*'):
 if path.suffix not in ['.c','.h','.inc'] or path.name.startswith('s90'):continue
 old=path.read_text();new=unwrap(old)
 new=re.sub(r'#ifdef S90_READ_DELAY\n.*?\n#endif\n','',new,flags=re.S)
 new=re.sub(r'^.*#include "s90_(lab|auto).h".*\n','',new,flags=re.M)
 if new!=old:path.write_text(new)
for path in (root/'src').glob('s90*'):path.unlink()
# The frame-work recorder has no remaining consumers in this candidate.
(root/'src/renderwork.h').unlink(missing_ok=True)

# Ordinary informational messages remain; suppress recurring debug summaries at
# the producer so their arguments (including focus strings) are not evaluated.
quiet_prefixes=('[qd','[quadro','[gpu-modos]','[gpu]','[swap]','FPS=','[gpu-tempo]','[tex-trace]','[tex-q]','[art]','[art-q]','[gpu-escada]','[tpk] quadros=')
muted=0
for name in ['main.c','tex_cache.c','tpk.c','gpunivel.c']:
 path=root/'src'/name;s=path.read_text()
 for match in reversed(list(re.finditer(r'\bprintf\s*\(\s*"([^"\n]*)',s))):
  if match.group(1).startswith(quiet_prefixes):
   s=s[:match.start()]+'NV_RC_QUIET'+s[match.start()+len('printf'):];muted+=1
 if 'NV_RC_QUIET(' in s:s='#include "rc_log.h"\n'+s
 path.write_text(s)
(root/'src/rc_log.h').write_text('#ifndef NV_RC_LOG_H\n#define NV_RC_LOG_H\n/* Arguments intentionally unevaluated; errors and startup recovery logs remain. */\n#define NV_RC_QUIET(...) ((void)0)\n#endif\n')

# .NET timing probes are distinct from the approved Debug update mechanism.
edit('tizen-tpk/Video.cs',lambda s:remove_blocks(s,lambda directive,body:directive=='#if NV_PERF_HOST'))
def host(s):
 s=remove_blocks(s,lambda directive,body:directive=='#if NV_PERF_HOST' and 'HostFrameTiming.' in body)
 s=s.replace('NV_PERF_HOST','NV_DEBUG_UPDATE_HOST')
 s=s.replace('note s90c-probe automation=1 contract=s90c-debug-lab-v1 gpu_timers=0','note release-candidate debug-update-channel=1 diagnostics=0')
 return s
edit('tizen-tpk/Program.cs',host)
edit('tizen-tpk/DebugUpdates.cs',lambda s:s.replace('NV_PERF_HOST','NV_DEBUG_UPDATE_HOST'))
edit('tizen-tpk/NuvioTpk/NuvioTpk.csproj',lambda s:s.replace('NV_PERF_HOST','NV_DEBUG_UPDATE_HOST').replace('<LangVersion>8.0</LangVersion>','<LangVersion>8.0</LangVersion>\n    <DebugType>none</DebugType>\n    <DebugSymbols>false</DebugSymbols>'))
edit('tizen-tpk/NuvioTpk/tizen-manifest.xml',lambda s:re.sub(r'(<manifest\b[^>]*\sversion=)"[^"]+"',r'\g<1>"1.0.15"',s,count=1))

# No experiments in the source/build candidate. Developer fixtures remain in
# the workspace, outside the candidate source archive and TPK.
for path in [root/'tools/samsung-lab',root/'build/samsung-lab']:
 if path.exists():
  import shutil
  shutil.rmtree(path)
remaining=[]
for path in (root/'src').glob('*'):
 if path.suffix in ['.c','.h','.inc']:
  text=path.read_text()
  if re.search(r'\b(s90_(feature|auto|diag|timeline|control)|S90_(CALL|VOID|SCOPE)|labProfilePreview)',text):remaining.append(str(path))
assert not remaining,remaining
a.output.mkdir(parents=True,exist_ok=True)
(a.output/'cleanup.json').write_text(json.dumps({'schema':1,'recurring_log_calls_muted':muted,'source_before_sha256':before,'experiments_removed':True,'direct_egl':False,'target_ring':False,'debug_updates_preserved':True,'tv_contacted':False},indent=2)+'\n')
print('Prepared isolated RC sources; retained optimisations, stripped probes and automation.')
