#if defined(NV_TPK) && defined(NV_SEM_ATUALIZACAO) && !defined(NV_TPK40)
#include "debug_update_bridge.h"
static char labToken[65];
static pthread_once_t labTokenOnce=PTHREAD_ONCE_INIT;
static void labTokenInit(void){unsigned char b[32];int fd=open("/dev/urandom",O_RDONLY);if(fd<0)return;size_t n=0;while(n<sizeof b){ssize_t r=read(fd,b+n,sizeof b-n);if(r<=0)break;n+=(size_t)r;}close(fd);if(n!=sizeof b)return;for(size_t i=0;i<n;i++)snprintf(labToken+2*i,3,"%02x",b[i]);}
static int labHeader(const char *cab,const char *name,char *out,size_t cap){
 const char *p=strstr(cab,"\r\n");int found=0;size_t len=strlen(name);if(!p)return 0;p+=2;
 while(*p && strncmp(p,"\r\n",2)){
  const char *end=strstr(p,"\r\n");if(!end)return 0;
  if((size_t)(end-p)>len&&!strncasecmp(p,name,len)&&p[len]==':'){
   if(found++)return 0;const char *v=p+len+1;while(v<end&&(*v==' '||*v=='\t'))v++;size_t n=(size_t)(end-v);if(n>=cap)return 0;memcpy(out,v,n);out[n]=0;
  }p=end+2;
 }return found;
}
static int debug_update_http(int fd,const char *method,const char *path,char *cab,size_t received){
 if(strncmp(path,"/perf",5))return 0;
 pthread_once(&labTokenOnce,labTokenInit);
 if(!strcmp(method,"GET")&&!strcmp(path,"/perf/state")){char state[400],body[600];snprintf(state,sizeof state,"{\"mode\":\"release-candidate\",\"diagnostics\":false}");int n=snprintf(body,sizeof body,"{\"state\":%s,\"token\":\"%s\"}",state,labToken);responderTexto(fd,200,"application/json",NULL,body,(size_t)n);return 1;}
 if(!strcmp(method,"GET")&&!strcmp(path,"/perf/update/state")){char out[2048];debug_update_state(out,sizeof out);responderTexto(fd,200,"application/json",NULL,out,strlen(out));return 1;}
 if(!strcmp(method,"POST")&&!strcmp(path,"/perf/update/command")){
  char token[80],length[20],type[80];const char *end=strstr(cab,"\r\n\r\n");char *stop=NULL;
  if(!labToken[0]||!labHeader(cab,"X-Nuvio-Perf-Token",token,sizeof token)||strcmp(token,labToken)||!labHeader(cab,"Content-Length",length,sizeof length)||!labHeader(cab,"Content-Type",type,sizeof type)||strcmp(type,"application/x-www-form-urlencoded")||!end)goto reject;
  long want=strtol(length,&stop,10);if(*stop||want<1||want>3500)goto reject;
  char body[3501];size_t offset=(size_t)(end+4-cab),have=received>offset?received-offset:0;if(have>(size_t)want)goto reject;memcpy(body,cab+offset,have);
  while(have<(size_t)want){ssize_t n=recv(fd,body+have,(size_t)want-have,0);if(n<=0)goto reject;have+=(size_t)n;}body[have]=0;
  if(memchr(body,0,have))goto reject;
  int ok=debug_update_queue(body);
  if(!ok)goto reject;
  responderTexto(fd,200,"application/json",NULL,"{\"ok\":true}",11);return 1;
 }
reject: responderTexto(fd,403,"text/plain",NULL,"Control rejected",16);return 1;
}
#else
#define debug_update_http(fd,method,path,cab,received) 0
#endif
