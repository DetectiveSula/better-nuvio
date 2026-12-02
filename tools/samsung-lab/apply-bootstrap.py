#!/usr/bin/env python3
"""Apply the phase-one additions only to an isolated unified-debug source copy."""
from pathlib import Path
import argparse, shutil, subprocess
ROOT=Path(__file__).resolve().parents[2]
HERE=Path(__file__).resolve().parent
p=argparse.ArgumentParser();p.add_argument('tree',type=Path);p.add_argument('--public-key',type=Path,required=True);a=p.parse_args();tree=a.tree.resolve()
if tree==ROOT or (tree/'.git').exists():raise SystemExit('Refusing to patch a Git checkout; use an isolated debug build copy')
if not (tree/'src/s90_lab.c').exists():raise SystemExit('Requires the consolidated unified-debug source as its base')
def change(path,old,new):
 f=tree/path;s=f.read_text()
 if s.count(old)!=1:raise SystemExit('Unexpected/previously patched source: '+path+' / '+old[:50])
 f.write_text(s.replace(old,new,1))
for name in ['s90_auto.c','s90_auto.h','s90_debug_bridge.c','s90_debug_bridge.h']:
 shutil.copy2(HERE/'device'/name,tree/'src'/name)
shutil.copy2(HERE/'device/DebugUpdates.cs',tree/'tizen-tpk/DebugUpdates.cs')
key=subprocess.run(['openssl','rsa','-pubin','-in',str(a.public_key.resolve()),'-outform','DER'],capture_output=True,check=True).stdout
(tree/'tizen-tpk/PerfDebugPublic.der').write_bytes(key)
change('tizen-tpk/NuvioTpk/NuvioTpk.csproj','    <Compile Include="../Carga.cs" />','    <Compile Include="../Carga.cs" />\n    <Compile Include="../DebugUpdates.cs" />\n    <EmbeddedResource Include="../PerfDebugPublic.der" LogicalName="NuvioTpk.PerfDebugPublic.der" />')
# Native automation runs on the existing app thread and uses its normal event,
# renderer and timing paths. Only numeric data reaches the report endpoints.
change('src/main.c','#include "s90_lab.h"','#include "s90_lab.h"\n#include "s90_auto.h"')
change('src/main.c','    while (SDL_PollEvent(&e)) {','''    while (SDL_PollEvent(&e)) {
#if defined(NV_TPK) && defined(NV_SEM_ATUALIZACAO) && !defined(NV_TPK40)
      if(s90_auto_running() && (((e.type==SDL_KEYDOWN||e.type==SDL_KEYUP)&&e.key.windowID!=0x50393043u)||e.type==SDL_MOUSEBUTTONDOWN||e.type==SDL_FINGERDOWN)){
        s90_auto_cancel(1);app_lab_scene(-1);continue;
      }
#endif''')
change('src/main.c','    app_atualizar(dt, agora);','    app_atualizar(dt, agora);\n    s90_auto_scene_tick(dt,agora);')
change('src/main.c','    perfTvFrame(agora, dtms);','''    perfTvFrame(agora, dtms);
#ifdef NV_TPK
    unsigned qhash=2166136261u;
    const unsigned qvals[]={gpun_nivel(),gfx_efeitos_leves(),ajustes_vidro(),ajustes_animacoes_reduzidas(),ajustes_qualidade_imagem(),ajustes_720p(),ajustes_1080p(),(unsigned)(ajustes_escala_texto()*1000)};
    for(unsigned qi=0;qi<sizeof qvals/sizeof *qvals;qi++)qhash=(qhash^qvals[qi])*16777619u;
    s90_auto_frame(dtms,fDes,fUpd,fSwap,tex_upl_n,qhash,app_lab_context(),dw,dh);
#endif''')
# app_lab_context is debug-only; production/legacy compile the entire block away.
f=tree/'src/main.c';s=f.read_text().replace('#ifdef NV_TPK\n    unsigned qhash','#if defined(NV_TPK) && defined(NV_SEM_ATUALIZACAO) && !defined(NV_TPK40)\n    unsigned qhash');f.write_text(s)
change('src/main.c','  if (entNE < ENT_N) entEspera[entNE++] = agora - quando;','  s90_auto_key_wait(agora-quando);\n  if (entNE < ENT_N) entEspera[entNE++] = agora - quando;')
change('src/main.c','    if (entNT < ENT_N) entTroca[entNT++] = agora - entPendente;','    s90_auto_key_handoff(agora-entPendente);\n    if (entNT < ENT_N) entTroca[entNT++] = agora - entPendente;')
change('src/tpk.c','#include "s90_lab.h"','#include "s90_lab.h"\n#include "s90_auto.h"')
change('src/tpk.c','  if(apertou)s90_cancel_hold();','  if(apertou){s90_cancel_hold();s90_auto_cancel(1);}')
# A preview of the real chooser, without routing into account/profile selection.
change('src/app.c','const char *app_tela_nome(void) {','''#if defined(NV_TPK) && defined(NV_SEM_ATUALIZACAO) && !defined(NV_TPK40)
static int labProfilePreview;
#endif
const char *app_tela_nome(void) {
#if defined(NV_TPK) && defined(NV_SEM_ATUALIZACAO) && !defined(NV_TPK40)
  if(labProfilePreview)return "escolha-perfil-preview";
#endif''')
change('src/app.c','void app_evento(const SDL_Event *e) {','''void app_evento(const SDL_Event *e) {
#if defined(NV_TPK) && defined(NV_SEM_ATUALIZACAO) && !defined(NV_TPK40)
  if(labProfilePreview && (e->type==SDL_KEYDOWN||e->type==SDL_KEYUP)){
    SDL_Keycode k=e->key.keysym.sym;
    if(k==SDLK_F1||k==SDLK_F11){labProfilePreview=0;perfilsel_continuar_ativo();}
    else if(k==SDLK_LEFT||k==SDLK_RIGHT){perfilsel_evento(e);return;}
    else return; // No selection, PIN entry or editing in a measurement preview.
  }
#endif''')
change('src/app.c','void app_desenhar(Uint32 agora) {','''void app_desenhar(Uint32 agora) {
#if defined(NV_TPK) && defined(NV_SEM_ATUALIZACAO) && !defined(NV_TPK40)
  if(labProfilePreview){perfilsel_desenhar(agora);return;}
#endif''')
f=tree/'src/app.c';s=f.read_text();s+='''
#if defined(NV_TPK) && defined(NV_SEM_ATUALIZACAO) && !defined(NV_TPK40)
int app_lab_scene(int scene){
  if(scene==-1){if(labProfilePreview){labProfilePreview=0;perfilsel_continuar_ativo();}return 1;}
  if(!login_concluido()||!perfilsel_concluido()||player_aberto())return 0;
  SDL_Event e;SDL_zero(e);e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_F1;app_evento(&e);
  if(strcmp(app_tela_nome(),"home")||!app_home_recebe_teclas()||!app_central_pode())return 0;
  if(scene==2){e.key.keysym.sym=SDLK_F11;app_evento(&e);return !strcmp(app_tela_nome(),"ajustes");}
  if(scene==3){perfilsel_iniciar();perfilsel_continuar_ativo();labProfilePreview=1;}
  return 1;
}
void app_lab_preview_tick(float dt,unsigned now){if(labProfilePreview)perfilsel_atualizar(dt,now);}
unsigned app_lab_context(void){return perfis_sessao_geracao();}
#endif
''';f.write_text(s)
change('src/perfilsel.c','void perfilsel_atualizar(float dt, Uint32 agora) {','''void perfilsel_atualizar(float dt, Uint32 agora) {
#if defined(NV_TPK) && defined(NV_SEM_ATUALIZACAO) && !defined(NV_TPK40)
  /* Test runs never invoke the existing particle-count quality adaptation. */
  extern int s90_auto_running(void);if(s90_auto_running())muralPressao=0;
#endif''')
# Add API11 host bootstrap, preserving existing NvCarga memfd/routing code.
change('tizen-tpk/Program.cs','        static bool soCarregada;','''        static bool soCarregada;
#if NV_PERF_HOST && NV_API11
        DebugUpdates debugUpdates;
        NuiTimer debugUpdateTimer;
#endif''')
old='''                // Isolated S90C diagnostic must run the bundled instrumented core.
                string staged = null;
                Etapa("note s90c-probe unified=1 runtime_panel=/perf bundle_only=1 gpu_timers=0");'''
new='''                string staged = null;
#if NV_API11
                debugUpdates=new DebugUpdates(dados,DebugUpdates.EmbeddedKey(),
                    bytes=>NvCarga.MemfdDlopen(bytes,out string reason),
                    handle=>NvCarga.RotearDllImport(typeof(Program).Assembly,handle,out string reason));
                carregou=debugUpdates.LoadSelected();
#endif
                Etapa("note s90c-probe automation=1 contract=s90c-debug-lab-v1 gpu_timers=0");'''
change('tizen-tpk/Program.cs',old,new)
# Do not fall back to a different native core in-process after a staged load error.
change('tizen-tpk/Program.cs','            catch { try { NvCarga.ApagarStaged(dados); } catch { } carregou = false; }','''            catch {
#if NV_PERF_HOST && NV_API11
                throw; // boot journal recovers on the next launch; avoid mixed cores
#else
                try { NvCarga.ApagarStaged(dados); } catch { } carregou=false;
#endif
            }''')
change('tizen-tpk/Program.cs','            Etapa("ok dlopen-so");','''            Etapa("ok dlopen-so");
#if NV_PERF_HOST && NV_API11
            debugUpdateTimer=new NuiTimer(500);
            debugUpdateTimer.Tick+=(sender,args)=>{debugUpdates?.Tick();if(debugUpdates!=null&&debugUpdates.RestartRequested){Sair("approved debug restart");return false;}return true;};
            debugUpdateTimer.Start();
#endif''')
change('tizen-tpk/Program.cs','            if (r > 0)\n            {','''            if (r > 0)
            {
#if NV_PERF_HOST && NV_API11
                debugUpdates?.Frame();
#endif''')
change('tizen-tpk/Program.cs','        protected override void OnPause()\n        {','''        protected override void OnPause()
        {
#if NV_PERF_HOST && NV_API11
            debugUpdates?.Pause(true);
#endif''')
change('tizen-tpk/Program.cs','        protected override void OnResume()\n        {','''        protected override void OnResume()
        {
#if NV_PERF_HOST && NV_API11
            debugUpdates?.Pause(false);
#endif''')
change('tizen-tpk/Program.cs','            if (saindo) return;','''#if NV_PERF_HOST && NV_API11
            debugUpdates?.CleanExit();
#endif
            if (saindo) return;''')
change('tizen-tpk/Program.cs','        protected override void OnTerminate()\n        {','''        protected override void OnTerminate()
        {
#if NV_PERF_HOST && NV_API11
            debugUpdates?.CleanExit();
#endif''')
change('src/tex_cache.c','#include "s90_lab.h"','#include "s90_lab.h"\n#include "s90_auto.h"')
change('src/tex_cache.c','  total = agora - ped;','  total = agora - ped;\n  s90_auto_art(total,dgDif(it->dgDecFim,it->dgDecIni),dgDif(uploadEm,it->dgDecFim),dgDif(agora,uploadEm));')
# Extend the existing authenticated local panel; ordinary routes remain GET-only.
p=tree/'src/s90_http.inc';s=p.read_text();s=s.replace('#include "s90_lab.h"','#include "s90_lab.h"\n#include "s90_auto.h"\n#include "s90_debug_bridge.h"',1)
anchor=' if(!strcmp(method,"POST")&&!strcmp(path,"/perf/control")){'
assert anchor in s
s=s.replace(anchor,''' if(!strcmp(method,"GET")&&!strcmp(path,"/perf/auto/state")){char out[700];s90_auto_state(out,sizeof out);responderTexto(fd,200,"application/json",NULL,out,strlen(out));return 1;}
 if(!strcmp(method,"GET")&&!strncmp(path,"/perf/auto/report?run=",22)){
  char *out=malloc(1024*1024);if(!out)goto reject;int ok=s90_auto_report(out,1024*1024,path+22);if(ok)responderTexto(fd,200,"application/json",NULL,out,strlen(out));free(out);if(!ok)goto reject;return 1;
 }
 if(!strcmp(method,"GET")&&!strcmp(path,"/perf/update/state")){char out[2048];s90_host_state(out,sizeof out);responderTexto(fd,200,"application/json",NULL,out,strlen(out));return 1;}
 if(!strcmp(method,"POST")&&(!strcmp(path,"/perf/control")||!strcmp(path,"/perf/auto/start")||!strcmp(path,"/perf/auto/cancel")||!strcmp(path,"/perf/update/command"))){''',1)
s=s.replace('want>160','want>3500').replace('char body[161]','char body[3501]')
s=s.replace('if(memchr(body,0,have)||!s90_control(body))goto reject;','''if(memchr(body,0,have))goto reject;
  int ok=0;
  if(!strcmp(path,"/perf/control"))ok=s90_control(body);
  else if(!strcmp(path,"/perf/auto/start"))ok=s90_auto_start(body);
  else if(!strcmp(path,"/perf/auto/cancel")&&!strcmp(body,"cancel=1")){s90_auto_cancel(0);ok=1;}
  else if(!strcmp(path,"/perf/update/command"))ok=s90_host_queue(body);
  if(!ok)goto reject;''',1);p.write_text(s)
print('Applied phase-one bootstrap additions to',tree)
