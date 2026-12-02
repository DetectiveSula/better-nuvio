#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <strings.h>
#include <stddef.h>
#include <sys/socket.h>
#include <fcntl.h>
#include <unistd.h>
#include <pthread.h>
extern const char *nv_tpk_debug_host_take(void);
extern int nv_tpk_lab_contract(void);
extern void nv_tpk_debug_host_publish(const char *);
static int responseCode;
static char responseBody[4096];
static void responderTexto(int fd,int code,const char *type,const char *extra,const char *body,size_t len){(void)fd;(void)type;(void)extra;assert(len<sizeof responseBody);responseCode=code;memcpy(responseBody,body,len);responseBody[len]=0;}
#include "debug_update_http.inc"
static void get(const char *path,int code){char req[500];snprintf(req,sizeof req,"GET %s HTTP/1.1\r\n\r\n",path);assert(debug_update_http(-1,"GET",path,req,strlen(req)));assert(responseCode==code);}
static void post(const char *path,const char *body,const char *token,int code){char req[4097];int n=snprintf(req,sizeof req,"POST %s HTTP/1.1\r\nContent-Length: %zu\r\nContent-Type: application/x-www-form-urlencoded\r\nX-Nuvio-Perf-Token: %s\r\n\r\n%s",path,strlen(body),token,body);assert(n>0&&n<sizeof req);assert(debug_update_http(-1,"POST",path,req,n));assert(responseCode==code);}
int main(void){
 get("/perf/state",200);assert(strlen(labToken)==64);assert(strstr(responseBody,"\"diagnostics\":false"));
 get("/perf",403);get("/perf/auto/state",403);post("/perf/control","diag=2",labToken,403);post("/perf/auto/start","run=fixture",labToken,403);
 get("/perf/update/state",200);assert(strstr(responseBody,"host-not-ready"));
 post("/perf/update/command","envelope=fixture","bad",403);post("/perf/update/command","envelope=fixture",labToken,200);
 post("/perf/update/command","envelope=second",labToken,403);assert(!strcmp(nv_tpk_debug_host_take(),"envelope=fixture"));assert(!*nv_tpk_debug_host_take());
 assert(nv_tpk_lab_contract()==1);nv_tpk_debug_host_publish("{\"status\":\"fixture\"}");get("/perf/update/state",200);assert(!strcmp(responseBody,"{\"status\":\"fixture\"}"));
 char bad[]="POST /perf/update/command HTTP/1.1\r\nContent-Length: 4000\r\nContent-Type: application/x-www-form-urlencoded\r\n\r\n";
 assert(debug_update_http(-1,"POST","/perf/update/command",bad,strlen(bad)));assert(responseCode==403);
 assert(!debug_update_http(-1,"GET","/log.txt",bad,strlen(bad)));
 puts("PASS: update transport/token/framing/queue preserved; experiment and automation routes rejected; normal logs unaffected");return 0;
}
