#include "familia.h"
#include "sessao.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static FamPartilhaConta lookup;
static const char *owner="fixture", *reply;
static int logged=1,status=200,requests,changeOwner,changeSession;
static uint64_t generation=1;
const char *i18n(const char *s){return s;}
void familia_definir_busca(FamBuscar f,void *u){(void)f;(void)u;}
void familia_definir_partilha_conta(FamPartilhaConta f){lookup=f;}
int sessao_logada(void){return logged;}
int sessao_identidade_local_copiar(char *u,size_t n,char *j,size_t m){snprintf(u,n,"%s",owner);snprintf(j,m,"fixture-token");return logged;}
int sessao_token_copiar(char *p,size_t n){snprintf(p,n,"fixture-token");return logged;}
uint64_t perfis_sessao_geracao(void){return generation;}
int perfis_sessao_atual(uint64_t s){return s==generation;}
char *nuvem_rpc_com(const char *name,const char *body,const char *token,int *st){
  assert(!strcmp(name,"sync_pull_profile_settings_blob"));
  assert(strstr(body,"\"p_profile_id\":2")&&strstr(body,"\"p_platform\":\"better_nuvio\""));
  assert(!strcmp(token,"fixture-token"));requests++;*st=status;
  if(changeOwner){owner="other";changeOwner=0;}
  if(changeSession){generation++;changeSession=0;}
  return strdup(reply);
}
int main(void){
  familia_rede_registrar();assert(lookup);
  reply="[{\"profile_id\":2,\"settings_json\":{\"fields\":{\"familyShareActivityLocal\":{\"type\":\"bool\",\"value\":true}}}}]";
  assert(lookup(2)==1&&requests==1);
  changeOwner=1;assert(lookup(2)==-1);owner="fixture";
  changeSession=1;assert(lookup(2)==-1);
  status=500;assert(lookup(2)==-1);status=200;
  reply="[]";assert(lookup(2)==-1);
  reply="[{\"settings_json\":{\"fields\":{}}}]";assert(lookup(2)==0);
  logged=0;int count=requests;assert(lookup(2)==-1&&requests==count);
  puts("PASS: consent RPC is shared, read-only, profile-scoped and rejects stale sessions/accounts");
}
