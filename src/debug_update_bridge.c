/* NV_TPK40: the debug updater bridge must never enter a production/legacy core. */
#include "debug_update_bridge.h"
#if defined(NV_TPK) && defined(NV_SEM_ATUALIZACAO) && !defined(NV_TPK40)
#include <pthread.h>
#include <stdio.h>
#include <string.h>
static pthread_mutex_t bridge=PTHREAD_MUTEX_INITIALIZER;
static char command[4096],status[2048]="{\"schema\":1,\"contract\":\"s90c-debug-lab-v1\",\"package_id\":\"NuvioDbg01.NuvioPlusDebug\",\"status\":\"host-not-ready\"}";
int debug_update_queue(const char *body){if(!body||strlen(body)>=sizeof command)return 0;pthread_mutex_lock(&bridge);int ok=!command[0];if(ok)snprintf(command,sizeof command,"%s",body);pthread_mutex_unlock(&bridge);return ok;}
void debug_update_state(char *out,size_t cap){pthread_mutex_lock(&bridge);snprintf(out,cap,"%s",status);pthread_mutex_unlock(&bridge);}
__attribute__((visibility("default"))) int nv_tpk_lab_contract(void){return 1;}
__attribute__((visibility("default"))) void nv_tpk_debug_host_publish(const char *json){if(!json||strlen(json)>=sizeof status)return;pthread_mutex_lock(&bridge);snprintf(status,sizeof status,"%s",json);pthread_mutex_unlock(&bridge);}
__attribute__((visibility("default"))) const char *nv_tpk_debug_host_take(void){static _Thread_local char copy[4096];pthread_mutex_lock(&bridge);memcpy(copy,command,sizeof copy);command[0]=0;pthread_mutex_unlock(&bridge);return copy;}
#endif
