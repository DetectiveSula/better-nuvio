#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static Uint32 fakeTime;
static Uint32 fake_ticks(void){return fakeTime;}
static int pushed;
static int navigation,minNavigation,maxNavigation,watchNavigation;
static int fake_push(SDL_Event *e){assert(e->key.keysym.sym!=SDLK_RETURN);assert(e->key.windowID==0x50393043u);pushed++;
 if(watchNavigation&&e->type==SDL_KEYDOWN){
  navigation+=e->key.keysym.sym==SDLK_RIGHT?1:-1;
  if(navigation<minNavigation)minNavigation=navigation;
  if(navigation>maxNavigation)maxNavigation=navigation;
 }
 return 1;}
#undef SDL_zero
#define SDL_zero(x) memset(&(x),0,sizeof(x))
#define SDL_GetTicks fake_ticks
#define SDL_PushEvent fake_push
#include "s90_auto.c"
static const char *current="home";
int app_lab_scene(int s){if(s<0)return 1;current=s==2?"ajustes":s==3?"escolha-perfil-preview":"home";return 1;}
void app_lab_preview_tick(float dt,unsigned now){(void)dt;(void)now;}
unsigned app_lab_context(void){return 3;}
const char *app_tela_nome(void){return current;}
void tex_estatisticas(int *a,int *b,long *c,int *d,long *e){*a=3;*b=0;*c=1024;*d=0;*e=0;}
static void begin(const char *id,const char *scene,const char *variant){char body[200];snprintf(body,sizeof body,"run=%s&scene=%s&variant=%s&seconds=5",id,scene,variant);assert(s90_auto_start(body));s90_auto_scene_tick(.02f,fakeTime);fakeTime+=4000;s90_auto_scene_tick(.02f,fakeTime);}
int main(int argc,char **argv){assert(argc==2);fakeTime=100;
 /* Test restoration from an explicit baseline despite different startup
  * defaults in the frozen and improved cores. */
 assert(s90_control("diag=1&gif=0&index=0&cull=0&hold=0"));
 const char *id="0123456789abcdef0123456789abcdef";
 begin(id,"home-scroll","gif");assert(s90_feature(1));
 for(int k=0;k<251;k++){s90_auto_frame(20,3,1,15,0,77,3,1920,1080);s90_auto_art(90,10,20,3);s90_auto_key_wait(8);s90_auto_key_handoff(20);fakeTime+=20;s90_auto_scene_tick(.02f,fakeTime);}
 assert(atomic_load(&stage)==DONE);assert(!s90_feature(1));assert(pushed>0);
 char *out=malloc(1024*1024);assert(s90_auto_report(out,1024*1024,id));FILE *f=fopen(argv[1],"w");assert(f);fputs(out,f);fclose(f);
 fakeTime+=100;begin(id,"settings-scroll","index");s90_auto_frame(20,3,1,15,0,77,3,1920,1080);current="menu";fakeTime+=20;s90_auto_scene_tick(.02f,fakeTime);assert(atomic_load(&stage)==INVALID);assert(!s90_feature(2));
 fakeTime+=100;begin(id,"profiles-preview","cull");s90_auto_cancel(1);s90_auto_scene_tick(.02f,fakeTime);assert(atomic_load(&stage)==CANCELED);assert(!s90_feature(4));
 fakeTime+=100;begin(id,"home-scroll","gif");s90_auto_frame(3000,2990,1,9,0,77,3,1920,1080);assert(atomic_load(&stage)==INVALID);assert(atomic_load(&failure)==8);assert(!s90_feature(1));
 fakeTime+=100;begin(id,"home-idle","baseline");s90_auto_frame(20,3,1,15,0,77,3,1920,1080);s90_auto_frame(20,3,1,15,0,78,3,1920,1080);assert(atomic_load(&stage)==INVALID);assert(atomic_load(&failure)==3);
 /* Replay variable callback periods, including a missed-second stall. The
  * gesture sequence must stay in columns 0..3, with no catch-up key burst. */
 const unsigned periods[][5]={{16,33,16,33,16},{17,33,17,33,16},{33,33,33,33,33},{20,20,20,20,20},{16,17,16,16,33}};
 for(unsigned p=0;p<sizeof periods/sizeof periods[0];p++){
  char body[200];snprintf(body,sizeof body,"run=%s&scene=home-scroll&variant=baseline&seconds=16",id);
  fakeTime+=100;assert(s90_auto_start(body));navigation=minNavigation=maxNavigation=0;watchNavigation=1;
  s90_auto_scene_tick(.02f,fakeTime);
  for(unsigned k=0;s90_auto_running();k++){
   unsigned dt=p==4&&k==100?1001:periods[p][k%5];fakeTime+=dt;s90_auto_scene_tick(dt/1000.f,fakeTime);
   s90_auto_frame(dt,3,1,10,0,77,3,1920,1080);
  }
  watchNavigation=0;assert(atomic_load(&stage)==DONE);assert(minNavigation==0&&maxNavigation==3);
 }
 fakeTime+=100;begin(id,"home-idle","baseline");s90_auto_frame(NAN,3,1,15,0,77,3,1920,1080);assert(atomic_load(&failure)==9);
 fakeTime+=100;begin(id,"home-scroll","baseline");current="menu";s90_auto_frame(20,3,1,15,0,77,3,1920,1080);assert(atomic_load(&failure)==2);
 fakeTime+=100;begin(id,"home-idle","baseline");fakeTime+=6000;s90_auto_scene_tick(.02f,fakeTime);assert(atomic_load(&failure)==10);
 assert(!s90_auto_start("run=bad&scene=home-idle&variant=baseline&seconds=5"));
 puts("PASS: simulated raw sampling, input queues, timed completion, scene guard, quality guard, manual cancel, emergency stall and runtime restoration");free(out);return 0;
}
