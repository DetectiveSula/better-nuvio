// Fresh-device account consent and in-flight account-change regression.
#include "familia.h"
#include "perfis.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <pthread.h>
#include <stdatomic.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <time.h>

static _Atomic Uint32 ticks=1000;
static ContaPerfil profiles[4];
static _Atomic uint64_t generation=1;
static pthread_t uiThread;
static int rowOn=1;
static _Atomic int answer=1, calls, changeDuringActivity, localReads;
static pthread_mutex_t gateLock=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t gateCond=PTHREAD_COND_INITIALIZER;
static int hold=1, entered;
const char *i18n(const char *s){return s;}
Uint32 SDL_GetTicks(void){return ticks;}
int perfis_n(void){return 4;}
int perfis_ativo(void){return 1;}
const ContaPerfil *perfis_item(int i){return i>=0&&i<4?&profiles[i]:NULL;}
int perfil_infantil(int p){return p==3;}
int perfil_infantil_ativo(void){return 0;}
int ajustes_familia(void){return rowOn;}
int ajustes_familia_partilha_perfil(int p){if(p==2)atomic_fetch_add(&localReads,1);return 0;} // No other profile ever opened here.
void desc_repetir(void){}
uint64_t perfis_sessao_geracao(void){return atomic_load(&generation);}
int perfis_sessao_atual(uint64_t s){return s==atomic_load(&generation);}
#define NV_PERFIL_SESSAO_FORTE
#include "../src/familia_app.c"

static int consent(int profile){
  assert(profile==2 && !pthread_equal(uiThread,pthread_self()));
  atomic_fetch_add(&calls,1);
  pthread_mutex_lock(&gateLock);entered=1;pthread_cond_broadcast(&gateCond);
  while(hold)pthread_cond_wait(&gateCond,&gateLock);
  pthread_mutex_unlock(&gateLock);
  return atomic_load(&answer);
}
static int activity(int profile,FamAtividade *out,int max,void *u){
  (void)u;assert(profile==2&&max>0);memset(out,0,sizeof *out);
  strcpy(out->id,"tt1234567");strcpy(out->tipo,"movie");out->posMs=2000;out->durMs=10000;out->quandoMs=1000;
  if(atomic_exchange(&changeDuringActivity,0)){atomic_fetch_add(&generation,1);familia_esquecer();}
  return 1;
}
static void awaitWorker(void){
  for(int i=0;i<2000;i++){
    if(!__atomic_load_n(&partilhaRodando,__ATOMIC_ACQUIRE)&&!__atomic_load_n(&fioRodando,__ATOMIC_ACQUIRE))return;
    usleep(1000);
  }
  assert(!"worker timed out");
}
static void releaseWorker(void){pthread_mutex_lock(&gateLock);hold=0;pthread_cond_broadcast(&gateCond);pthread_mutex_unlock(&gateLock);awaitWorker();}
static void step(void){ticks+=6000;familia_passo();awaitWorker();}
int main(void){
  uiThread=pthread_self();
  for(int i=0;i<4;i++){profiles[i].indice=i+1;snprintf(profiles[i].nome,sizeof profiles[i].nome,"P%d",i+1);}
  profiles[3].temPin=1;
  familia_definir_busca(activity,NULL);familia_definir_partilha_conta(consent);
  familia_passo(); // Starts consent discovery even with zero local eligible profiles.
  pthread_mutex_lock(&gateLock);while(!entered)pthread_cond_wait(&gateCond,&gateLock);pthread_mutex_unlock(&gateLock);
  FamCartao out[FAM_MAX];assert(familia_cartoes(out,FAM_MAX)==0);
  // Navigation's next snapshot does not wait for the blocked account read.
  ticks+=6000;familia_passo();assert(familia_cartoes(out,FAM_MAX)==0);
  releaseWorker();int reads=atomic_load(&localReads);step();
  assert(familia_cartoes(out,FAM_MAX)==1&&out[0].perfil==2&&atomic_load(&calls)==1);
  assert(atomic_load(&localReads)==reads);
  puts("PASS: fresh install discovers opted-in profile on a worker; child/PIN targets excluded");
  puts("PASS: cached account consent avoids local profile-settings reads");
  // A later authoritative Off overrides any earlier account result.
  atomic_store(&answer,0);familia_ajuste_mudou();awaitWorker();step();
  assert(familia_cartoes(out,FAM_MAX)==0);
  puts("PASS: account sharing Off removes the card");
  // A reply already in flight must not refill consent after logout/reset.
  pthread_mutex_lock(&gateLock);hold=1;entered=0;pthread_mutex_unlock(&gateLock);
  atomic_store(&answer,1);familia_ajuste_mudou();
  pthread_mutex_lock(&gateLock);while(!entered)pthread_cond_wait(&gateCond,&gateLock);pthread_mutex_unlock(&gateLock);
  atomic_fetch_add(&generation,1);familia_esquecer();releaseWorker();
  assert(partilhaConta[2]==0&&familia_cartoes(out,FAM_MAX)==0);
  step(); // New account obtains its own consent, never the stale reply.
  atomic_store(&changeDuringActivity,1);step();
  assert(familia_cartoes(out,FAM_MAX)==0&&partilhaConta[2]==0);
  puts("PASS: activity response from a previous account cannot republish a card");
  rowOn=0;step();assert(familia_cartoes(out,FAM_MAX)==0);
  puts("PASS: stale account reply discarded and consent cache cleared");
}
