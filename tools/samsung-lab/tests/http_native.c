/* Actual debug route/parser and bridge with in-memory response transport. */
#define main automation_fixture_main
#include "auto_native.c"
#undef main
#include <strings.h>
#include <sys/socket.h>
#include <fcntl.h>
extern const char *nv_tpk_debug_host_take(void);
extern int nv_tpk_lab_contract(void);
extern void nv_tpk_debug_host_publish(const char *);
static int responseCode;
static char responseBody[1024*1024];
static void responderTexto(int fd,int code,const char *type,const char *extra,const char *body,size_t len){(void)fd;(void)type;(void)extra;assert(len<sizeof responseBody);responseCode=code;memcpy(responseBody,body,len);responseBody[len]=0;}
#include "s90_http.inc"
static void get(const char *path,int code){char req[500];snprintf(req,sizeof req,"GET %s HTTP/1.1\r\n\r\n",path);assert(s90_http(-1,"GET",path,req,strlen(req)));assert(responseCode==code);}
static void post(const char *path,const char *body,const char *token,int code){char req[4097];int n=snprintf(req,sizeof req,"POST %s HTTP/1.1\r\nContent-Length: %zu\r\nContent-Type: application/x-www-form-urlencoded\r\nX-Nuvio-Perf-Token: %s\r\n\r\n%s",path,strlen(body),token,body);assert(n>0&&n<sizeof req);assert(s90_http(-1,"POST",path,req,n));assert(responseCode==code);}
int main(void){fakeTime=100;
 get("/perf/state",200);assert(strlen(labToken)==64);
 const char *id="abcdef0123456789abcdef0123456789";
 const char *body="run=abcdef0123456789abcdef0123456789&scene=home-idle&variant=baseline&seconds=5";
 post("/perf/auto/start",body,"bad",403);post("/perf/auto/start",body,labToken,200);post("/perf/auto/start",body,labToken,403);
 get("/perf/auto/state",200);assert(strstr(responseBody,"requested"));s90_auto_scene_tick(.02f,fakeTime);fakeTime+=4000;s90_auto_scene_tick(.02f,fakeTime);
 for(int k=0;k<250;k++){s90_auto_frame(20,3,1,15,0,77,3,1920,1080);fakeTime+=20;s90_auto_scene_tick(.02f,fakeTime);}
 char path[100];snprintf(path,sizeof path,"/perf/auto/report?run=%s",id);get(path,200);assert(strstr(responseBody,"\"status\":\"done\""));assert(strstr(responseBody,"art_total_ms"));
 get("/perf/auto/report?run=bad",403);get("/perf/update/state",200);assert(strstr(responseBody,"host-not-ready"));
 post("/perf/update/command","envelope=fixture",labToken,200);post("/perf/update/command","envelope=other",labToken,403);
 assert(!strcmp(nv_tpk_debug_host_take(),"envelope=fixture"));assert(!*nv_tpk_debug_host_take());assert(nv_tpk_lab_contract()==1);
 nv_tpk_debug_host_publish("{\"status\":\"fixture\"}");get("/perf/update/state",200);assert(!strcmp(responseBody,"{\"status\":\"fixture\"}"));
 post("/perf/auto/cancel","cancel=1",labToken,200);get("/perf/auto/start",403);
 puts("PASS: actual native HTTP route parsing, tokens, run ownership, reports, update queue, bounded bridge and cancellation");return 0;
}
