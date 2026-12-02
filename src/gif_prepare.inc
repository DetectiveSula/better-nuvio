/* Native animation preparation: One preparation worker, one replaceable
 * request/result. It never calls GL, waits for the UI, or accesses accounts. */
#if defined(NV_TPK) && !defined(NV_TPK40)
typedef struct { GifFio *fio; int animated,tw,th,w,h; unsigned char magic[4]; } GifPrepared;
static pthread_mutex_t prepLock=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t prepChanged=PTHREAD_COND_INITIALIZER;
static pthread_once_t prepOnce=PTHREAD_ONCE_INIT;
static unsigned prepWanted,prepDone;
static int prepWidth,prepReady,prepOk;
static char prepPath[512];
static GifPrepared prepared;
static void prepFree(GifPrepared *p){if(p->fio)gif_fio_fechar(p->fio);memset(p,0,sizeof *p);}
static void *prepWorker(void *unused){
 (void)unused;unsigned processed=0;
 for(;;){
  char path[512];int width;unsigned generation;
  pthread_mutex_lock(&prepLock);
  while(processed==prepWanted)pthread_cond_wait(&prepChanged,&prepLock);
  generation=prepWanted;width=prepWidth;memcpy(path,prepPath,sizeof path);pthread_mutex_unlock(&prepLock);
  GifPrepared result={0};
  if(path[0]){
   size_t n=0;unsigned char *b=lerTudo(path,&n);GifQuadro q[2];
   if(b){
    memcpy(result.magic,b,n<4?n:4);
    result.animated=gif_mapear(b,n,q,2)>1 || (gif_webp_suportado()&&gif_webp_animado_bytes(b,n));
    if(result.animated){
     if(gif_webp_suportado()&&gif_webp_animado_bytes(b,n)){result.tw=1+(b[24]|b[25]<<8|b[26]<<16);result.th=1+(b[27]|b[28]<<8|b[29]<<16);}
     else{result.tw=b[6]|b[7]<<8;result.th=b[8]|b[9]<<8;}
     gif_tamanho_saida(result.tw,result.th,width,&result.w,&result.h);
     result.fio=gif_fio_abrir(b,n,result.w,result.h);b=NULL;
     if(!result.fio)result.animated=0;
    }
    free(b);
   }
  }
  pthread_mutex_lock(&prepLock);GifPrepared old=prepared;memset(&prepared,0,sizeof prepared);
  processed=generation;prepDone=generation;
  if(generation==prepWanted){prepared=result;memset(&result,0,sizeof result);prepReady=1;}
  pthread_mutex_unlock(&prepLock);prepFree(&old);prepFree(&result);
 }
 return NULL;
}
static void prepInit(void){pthread_t t;if(pthread_create(&t,NULL,prepWorker,NULL)==0){pthread_detach(t);prepOk=1;}}
/* -2 unavailable/disabled, -1 pending, 0 static/invalid, 1 animated. */
static int gif_prepare_poll(const char *path,int width,unsigned char magic[4]){
 pthread_once(&prepOnce,prepInit);if(!prepOk)return -2;
 if(!path||strlen(path)>=sizeof prepPath)return -2;
 if(pthread_mutex_trylock(&prepLock)!=0)return -1;
 if(strcmp(prepPath,path)||prepWidth!=width||(!prepReady&&prepDone==prepWanted)){snprintf(prepPath,sizeof prepPath,"%s",path);prepWidth=width;prepWanted++;prepReady=0;pthread_cond_signal(&prepChanged);}
 int answer=prepReady&&prepDone==prepWanted?prepared.animated:-1;
 if(answer>=0 && magic)memcpy(magic,prepared.magic,4);
 pthread_mutex_unlock(&prepLock);return answer;
}
static int gif_prepare_take(const char *path,int width,GifFio **f,int *tw,int *th,int *w,int *h){
 if(gif_prepare_poll(path,width,NULL)!=1)return 0;
 if(pthread_mutex_trylock(&prepLock)!=0)return 0;
 int ok=prepReady&&prepDone==prepWanted&&!strcmp(prepPath,path)&&prepWidth==width&&prepared.fio;
 if(ok){*f=prepared.fio;prepared.fio=NULL;*tw=prepared.tw;*th=prepared.th;*w=prepared.w;*h=prepared.h;}
 pthread_mutex_unlock(&prepLock);return ok;
}
static void gif_prepare_cancel(void){
 if(!prepOk)return;
 /* A contended worker lock is held only for copies/publication, never I/O.
  * Incrementing a generation under this lock rejects any in-flight result. */
 pthread_mutex_lock(&prepLock);prepPath[0]=0;prepWanted++;prepReady=0;pthread_cond_signal(&prepChanged);pthread_mutex_unlock(&prepLock);
}
#else
#define gif_prepare_poll(path,width,magic) (-2)
#define gif_prepare_take(path,width,f,tw,th,w,h) 0
#define gif_prepare_cancel() ((void)0)
#endif
