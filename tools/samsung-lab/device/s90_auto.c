/* NV_TPK40: excluded from legacy and all production targets. */
#include "s90_auto.h"
#if defined(NV_TPK) && defined(NV_SEM_ATUALIZACAO) && !defined(NV_TPK40)
#include "s90_lab.h"
#include "app.h"
#include "tex_cache.h"
#include <SDL2/SDL.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>
#include <unistd.h>
#define CAP 8192
#define INPUT_CAP 512
static pthread_mutex_t requestLock=PTHREAD_MUTEX_INITIALIZER;
static pthread_rwlock_t reportLock=PTHREAD_RWLOCK_INITIALIZER;
enum { IDLE,REQUESTED,WARMUP,MEASURING,DONE,INVALID,CANCELED };
static atomic_int stage=IDLE,cancelled=0,publishedN=0,failure=0;
static char boot[33],runId[33];
static const char *scenes[]={"home-idle","home-scroll","settings-scroll","profiles-preview"};
static const char *variants[]={"baseline","gif","index","cull"};
static const char *statuses[]={"idle","requested","warmup","measuring","done","invalid","canceled"};
static int scene,variant,seconds,n,nWait,nHandoff,overflow,interrupted;
static unsigned since,warmUntil,stopAt,lastKey,keyStep,lastMemory,qualityId,contextId,upCount,stalls,queuePeak;
static int viewW,viewH;static double rssPeak=-1;
static int savedMask,savedDiag,targetMask;
static double frameData[4][CAP],inputWait[INPUT_CAP],inputHandoff[INPUT_CAP];
static double artData[4][INPUT_CAP];static int artN;
static int bootOk;
static pthread_once_t initOnce=PTHREAD_ONCE_INIT;
static unsigned ticks(void){return SDL_GetTicks();}
static void init(void){FILE *f=fopen("/dev/urandom","rb");unsigned char b[16];size_t got=f?fread(b,1,16,f):0;if(f)fclose(f);if(got!=16){memset(boot,'0',32);boot[32]=0;return;}bootOk=1;for(int k=0;k<16;k++)snprintf(boot+2*k,3,"%02x",b[k]);}
static int mask(void){return s90_feature(1)|(s90_feature(2)<<1)|(s90_feature(4)<<2);}
static void setConfig(int m,int d){char b[100];snprintf(b,sizeof b,"diag=%d&gif=%d&index=%d&cull=%d&hold=0",d,m&1,!!(m&2),!!(m&4));s90_control(b);}
void s90_auto_cancel(int user){atomic_store(&cancelled,user?2:1);}
int s90_auto_running(void){int s=atomic_load(&stage);return s==REQUESTED||s==WARMUP||s==MEASURING;}
static int active(void){int s=atomic_load(&stage);return s==WARMUP||s==MEASURING;}
static void finish(int result){
 if(mask()==targetMask && s90_diag()==1)setConfig(savedMask,savedDiag);
 (void)app_lab_scene(-1); // End only the read-only preview, not a profile/session.
 atomic_store_explicit(&publishedN,n,memory_order_release);atomic_store_explicit(&stage,result,memory_order_release);
}
static void inject(int key){SDL_Event e;SDL_zero(e);e.type=SDL_KEYDOWN;e.key.timestamp=ticks();e.key.keysym.sym=key;e.key.windowID=0x50393043u;SDL_PushEvent(&e);e.type=SDL_KEYUP;SDL_PushEvent(&e);}
int s90_auto_start(const char *body){
 char id[33],sc[32],var[16];unsigned duration;int end=0;
 if(!body||sscanf(body,"run=%32[0-9a-f]&scene=%31[a-z-]&variant=%15[a-z]&seconds=%2u%n",id,sc,var,&duration,&end)!=4||body[end]||strlen(id)!=32||duration<5||duration>60)return 0;
 int a=-1,b=-1;for(int k=0;k<4;k++){if(!strcmp(sc,scenes[k]))a=k;if(!strcmp(var,variants[k]))b=k;}if(a<0||b<0)return 0;
 pthread_once(&initOnce,init);if(!bootOk)return 0;pthread_mutex_lock(&requestLock);
 int s=atomic_load(&stage);if(s==REQUESTED||s==WARMUP||s==MEASURING){pthread_mutex_unlock(&requestLock);return 0;}
 memcpy(runId,id,33);scene=a;variant=b;seconds=(int)duration;atomic_store(&failure,0);atomic_store(&cancelled,0);since=ticks();atomic_store(&stage,REQUESTED);pthread_mutex_unlock(&requestLock);return 1;
}
void s90_auto_state(char *out,size_t cap){
 pthread_once(&initOnce,init);pthread_mutex_lock(&requestLock);int s=atomic_load(&stage);
 snprintf(out,cap,"{\"schema\":1,\"contract\":\"s90c-debug-lab-v1\",\"package_id\":\"NuvioDbg01.NuvioPlusDebug\",\"boot\":\"%s\",\"run\":\"%s\",\"status\":\"%s\",\"frames\":%d}",boot,runId,statuses[s],atomic_load(&publishedN));pthread_mutex_unlock(&requestLock);
}
static int expected(const char *s){return scene<2?!strcmp(s,"home"):scene==2?!strcmp(s,"ajustes"):!strcmp(s,"escolha-perfil-preview");}
void s90_auto_scene_tick(float dt,unsigned now){
 int s=atomic_load(&stage);
 if(s==REQUESTED){
  if(pthread_rwlock_trywrlock(&reportLock))return;
  n=nWait=nHandoff=artN=overflow=interrupted=0;upCount=stalls=queuePeak=0;rssPeak=-1;lastKey=lastMemory=0;qualityId=contextId=0;atomic_store(&publishedN,0);
  viewW=viewH=0;keyStep=0;lastKey=now;
  if(atomic_load(&cancelled)||now-since>5000){atomic_store(&stage,atomic_load(&cancelled)?CANCELED:INVALID);pthread_rwlock_unlock(&reportLock);return;}
  savedMask=mask();savedDiag=s90_diag();targetMask=variant?1<<(variant-1):0;
  setConfig(targetMask,1);
  if(!app_lab_scene(scene)){atomic_store(&failure,1);finish(INVALID);pthread_rwlock_unlock(&reportLock);return;}
  warmUntil=now+4000;stopAt=warmUntil+(unsigned)seconds*1000;atomic_store(&stage,WARMUP);pthread_rwlock_unlock(&reportLock);
 }
 if(!active())return;
 if(atomic_load(&cancelled)){interrupted=atomic_load(&cancelled)==2;atomic_store(&failure,interrupted?6:7);finish(CANCELED);return;}
 if(mask()!=targetMask||s90_diag()!=1){interrupted=1;atomic_store(&failure,3);finish(INVALID);return;}
 if(now-since>90000){atomic_store(&failure,4);finish(INVALID);return;}
 app_lab_preview_tick(dt,now);
 if(!expected(app_tela_nome())){atomic_store(&failure,2);finish(INVALID);return;}
 if((int)(now-stopAt)>=0){if(n<100)atomic_store(&failure,10);finish(n>=100?DONE:INVALID);return;}
 if((int)(now-warmUntil)>=0)atomic_store(&stage,MEASURING);
 if(scene && now-lastKey>=200){lastKey=now;
  /* Advance only for an emitted gesture. Wall-clock slots skip at 30/60 Hz
   * mixtures and used to inject extra LEFTs into Home's sidebar. No catch-up
   * burst: a slow frame must not create a queue of stale navigation events. */
  int key=scene==2?(keyStep/5%2?SDLK_UP:SDLK_DOWN):(keyStep/3%2?SDLK_LEFT:SDLK_RIGHT);keyStep++;inject(key);
 }
}
void s90_auto_frame(double frame,double draw,double update,double handoff,unsigned uploads,unsigned quality,unsigned context,int width,int height){
 if(!active())return;
 if(atomic_load(&stage)!=MEASURING)return;
 if(!isfinite(frame)||frame<=0||frame>120000){atomic_store(&failure,9);finish(INVALID);return;}
 if(!expected(app_tela_nome())){atomic_store(&failure,2);finish(INVALID);return;}
 if(n==0){qualityId=quality;contextId=context;viewW=width;viewH=height;}
 if(quality!=qualityId||context!=contextId||width!=viewW||height!=viewH){atomic_store(&failure,3);finish(INVALID);return;}
 if(n==CAP){overflow=1;atomic_store(&failure,5);finish(INVALID);return;}
 frameData[0][n]=frame;frameData[1][n]=draw;frameData[2][n]=update;frameData[3][n]=handoff;n++;upCount+=uploads;stalls+=frame>=100;atomic_store(&publishedN,n);
 if(variant && frame>=2000){atomic_store(&failure,8);finish(INVALID);return;}
 unsigned now=ticks();if(now-lastMemory>=1000){lastMemory=now;long pages=0;FILE *f=fopen("/proc/self/statm","r");if(f){if(fscanf(f,"%*s %ld",&pages)==1){double mb=(double)pages*sysconf(_SC_PAGESIZE)/1048576.;if(mb>rssPeak)rssPeak=mb;}fclose(f);}int items,pend,hot;long bytes,hotBytes;tex_estatisticas(&items,&pend,&bytes,&hot,&hotBytes);if((unsigned)pend>queuePeak)queuePeak=(unsigned)pend;}
}
/* Called only by the app-thread texture publication path; no allocation or locks. */
void s90_auto_art(unsigned total,unsigned decode,unsigned queued,unsigned upload){
 if(atomic_load(&stage)!=MEASURING)return;
 if(artN==INPUT_CAP){overflow=1;return;}
 artData[0][artN]=total;artData[1][artN]=decode;artData[2][artN]=queued;artData[3][artN++]=upload;
}
void s90_auto_key_wait(unsigned ms){if(atomic_load(&stage)==MEASURING){if(nWait<INPUT_CAP)inputWait[nWait++]=ms;else overflow=1;}}
void s90_auto_key_handoff(unsigned ms){if(atomic_load(&stage)==MEASURING){if(nHandoff<INPUT_CAP)inputHandoff[nHandoff++]=ms;else overflow=1;}}
static int add(char **p,size_t *left,const char *text){size_t n=strlen(text);if(n>=*left)return 0;memcpy(*p,text,n);*p+=n;*left-=n;**p=0;return 1;}
static int array(char **p,size_t *left,const char *name,double *xs,int count){char b[100];snprintf(b,sizeof b,",\"%s\":[",name);if(!add(p,left,b))return 0;for(int i=0;i<count;i++){snprintf(b,sizeof b,"%s%.3f",i?",":"",xs[i]);if(!add(p,left,b))return 0;}return add(p,left,"]");}
int s90_auto_report(char *out,size_t cap,const char *id){
 int s=atomic_load_explicit(&stage,memory_order_acquire);if(s!=DONE&&s!=INVALID&&s!=CANCELED)return 0;
 pthread_rwlock_rdlock(&reportLock);pthread_mutex_lock(&requestLock);s=atomic_load(&stage);
 if(strcmp(id,runId)||(s!=DONE&&s!=INVALID&&s!=CANCELED)){pthread_mutex_unlock(&requestLock);pthread_rwlock_unlock(&reportLock);return 0;}
 char *p=out;size_t left=cap;char b[900],memory[40];if(rssPeak<0)strcpy(memory,"null");else snprintf(memory,sizeof memory,"%.2f",rssPeak);
 snprintf(b,sizeof b,"{\"schema\":1,\"contract\":\"s90c-debug-lab-v1\",\"package_id\":\"NuvioDbg01.NuvioPlusDebug\",\"run\":\"%s\",\"boot\":\"%s\",\"scene\":\"%s\",\"variant\":\"%s\",\"status\":\"%s\",\"quality\":%u,\"context\":%u,\"width\":%d,\"height\":%d,\"rss_peak_mb\":%s,\"art_queue_peak\":%u,\"uploads\":%u,\"stall_count\":%u,\"overflow\":%d,\"interrupted\":%d,\"failure_code\":%d",runId,boot,scenes[scene],variants[variant],statuses[s],qualityId,contextId,viewW,viewH,memory,queuePeak,upCount,stalls,overflow,interrupted,atomic_load(&failure));
 int ok=add(&p,&left,b)&&array(&p,&left,"frames_ms",frameData[0],n)&&array(&p,&left,"draw_ms",frameData[1],n)&&array(&p,&left,"update_ms",frameData[2],n)&&array(&p,&left,"handoff_ms",frameData[3],n)&&array(&p,&left,"input_wait_ms",inputWait,nWait)&&array(&p,&left,"input_handoff_ms",inputHandoff,nHandoff)&&array(&p,&left,"art_total_ms",artData[0],artN)&&array(&p,&left,"art_decode_ms",artData[1],artN)&&array(&p,&left,"art_upload_queue_ms",artData[2],artN)&&array(&p,&left,"art_upload_ms",artData[3],artN)&&add(&p,&left,"}");
 pthread_mutex_unlock(&requestLock);pthread_rwlock_unlock(&reportLock);return ok;
}
#endif
