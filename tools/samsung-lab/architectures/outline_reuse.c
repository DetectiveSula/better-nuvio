/* Compare the actual retained text path with its frozen eight-stamp reference.
 * Readbacks validate pixels; throughput samples below have no per-frame reads. */
#include "gl_counts.h"
#include NV_LAB_GFX_SOURCE
#include NV_LAB_TEXT_SOURCE
#include "dados.h"
#include <assert.h>
#include <sys/resource.h>
enum { WIDTH=1920,HEIGHT=1080,IMAGE_BYTES=WIDTH*HEIGHT*4 };
#include "reference_outline.inc"
static TxtLinha line[2];
static void paint(int cached,int frame,int kind){
 txt_novo_quadro();
 gfx_novo_quadro();gfx_sem_recorte();
 glClearColor(.12f,.18f,.23f,1);glClear(GL_COLOR_BUFFER_BIT);
 if(kind==4)gfx_opacidade_grupo=.5f;
 if(kind==5)gfx_transformar(960,540,.97f,0,0);
 if(kind==6)gfx_escala_sair(1.125f);
 if(kind==7)gfx_recorte(400,800,800,240);
 for(int i=0;i<2;i++){
  float x=300+(kind==2?(frame%3)*.33f:0),y=820+i*80;
  float a=kind==1?(frame%10+1)/10.f:1;
  if(cached)txt_desenhar_borda(line[i],x,y,1,a);
  else reference_outline(line[i],x,y,1,a);
 }
 gfx_sem_recorte();gfx_sem_transformar();gfx_escala_sair(1);gfx_opacidade_grupo=1;
 if(kind==3)gfx_vidro((GfxRect){250,800,1300,230},.05f,GFX_VIDRO_PAINEL,.1f,.8f,1);
 gfx_ambiente_descarregar();
}
static double clockms(void){return SDL_GetPerformanceCounter()*1000.0/SDL_GetPerformanceFrequency();}
int main(int argc,char **argv){
 assert(argc==3);setvbuf(stdout,NULL,_IOLBF,0);setenv("NUVIO_DADOS",argv[1],1);dados_iniciar(NULL);ajustes_dir(argv[1]);
 setenv("NUVIO_SHOT_VIDRO_FOSCO","1",1);setenv("NUVIO_SHOT_VIDRO_QUAL","2",1);ajustes_teste_vidro_env();
 assert(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER));SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,2);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,1);
 SDL_Window *window=SDL_CreateWindow("outline reuse",0,0,64,64,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);assert(window);
 SDL_GLContext context=SDL_GL_CreateContext(window);assert(context);SDL_GL_SetSwapInterval(0);
 GfxMini output={0};assert(gfx_mini_alvo(&output,WIDTH,HEIGHT));glBindFramebuffer(GL_FRAMEBUFFER,output.fbo);glViewport(0,0,WIDTH,HEIGHT);gfx_tamanho_alvo(WIDTH,HEIGHT);assert(gfx_iniciar());
 assert(txt_iniciar(argv[2],1));
 const char *strings[]={"The same outline should only be rendered once.","Two subtitle lines keep their own cached masks."};
 for(int i=0;i<2;i++){line[i]=txt_linha(TXT_LEG_100,strings[i],0,0,0,255);assert(line[i].tex);}
 unsigned char *reference=malloc(IMAGE_BYTES),*actual=malloc(IMAGE_BYTES);assert(reference&&actual);
 const char *names[]={"two-lines","alpha-fades","fractional-position","glass-over-outline","group-alpha","group-transform","scale","scissor"};
 for(int kind=0;kind<8;kind++){
  bordaCacheLimpar();
  for(int f=0;f<12;f++){
   paint(0,f,kind);glReadPixels(0,0,WIDTH,HEIGHT,GL_RGBA,GL_UNSIGNED_BYTE,reference);
   quadroTxt--; /* Reference/candidate are alternatives for the same frame. */
   paint(1,f,kind);glReadPixels(0,0,WIDTH,HEIGHT,GL_RGBA,GL_UNSIGNED_BYTE,actual);
   assert(!memcmp(reference,actual,IMAGE_BYTES));assert(glGetError()==GL_NO_ERROR);
  }
  printf("PASS: outline %s frames=12 changed_rgba_bytes=0\n",names[kind]);
 }
 /* Clear/evict/re-rasterize so a reused texture name cannot serve stale ink. */
 unsigned long revision=bordaRevisao;txt_aliviar();assert(bordaRevisao!=revision);
 for(int i=0;i<2;i++){line[i]=txt_linha(TXT_LEG_100,strings[1-i],0,0,0,255);assert(line[i].tex);}
 paint(0,0,0);glReadPixels(0,0,WIDTH,HEIGHT,GL_RGBA,GL_UNSIGNED_BYTE,reference);
 paint(1,0,0);glReadPixels(0,0,WIDTH,HEIGHT,GL_RGBA,GL_UNSIGNED_BYTE,actual);assert(!memcmp(reference,actual,IMAGE_BYTES));
 puts("PASS: outline cache invalidates when text textures are deleted/replaced");
 if(getenv("NV_LAB_SKIP_BENCH"))goto cleanup;
 const int scenes[]={0,3,2,4};
 for(unsigned scene=0;scene<sizeof scenes/sizeof scenes[0];scene++)
 for(int pair=0;pair<5;pair++)for(int j=0;j<2;j++){
  int kind=scenes[scene];
  int cached=(pair+j)%2;for(int f=0;f<48;f++)paint(cached,f,kind);glFinish();
  memset(&calls,0,sizeof calls);double begin=clockms();enum { N=240 };double frames[N];
  unsigned captures=0,blurPasses=0;
  for(int f=0;f<N;f++){double t=clockms();paint(cached,f,kind);frames[f]=clockms()-t;captures+=gfx_vidro_capturas;blurPasses+=gfx_vidro_passadas;}
  double submit=clockms()-begin;glFinish();double finish=clockms()-begin;size_t retained=0;
  for(int i=0;i<BORDA_CACHE_N;i++)retained+=(size_t)bordaCache[i].mini.w*bordaCache[i].mini.h*4;
  assert(retained<=BORDA_CACHE_BYTES);
  printf("{\"benchmark\":\"outline\",\"scene\":%d,\"pair\":%d,\"cached\":%d,\"frames\":%d,\"submit_total_ms\":%.6f,\"complete_total_ms\":%.6f,\"draws\":%u,\"clears\":%u,\"queries\":%u,\"fbo_binds\":%u,\"texture_allocations_during_frames\":%u,\"captures\":%u,\"blur_passes\":%u,\"retained_bytes\":%zu,\"cpu_frame_ms\":[",kind,pair,cached,N,submit,finish,calls.draws,calls.clears,calls.queries,calls.binds,calls.allocations,captures,blurPasses,retained);
  for(int f=0;f<N;f++)printf("%s%.6f",f?",":"",frames[f]);puts("]}");
 }
cleanup:
 free(reference);free(actual);txt_encerrar();gfx_encerrar();gfx_mini_liberar(&output);SDL_GL_DeleteContext(context);SDL_DestroyWindow(window);SDL_Quit();return 0;
}
