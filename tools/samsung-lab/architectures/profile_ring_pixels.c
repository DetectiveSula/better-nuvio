/* Actual Nuvio renderer, synthetic layer composition. Readback synchronizes the
 * GPU, so this proves local pixels/cache behaviour, NEVER performance benefit. */
#ifdef NV_LAB_BENCH
#include "gl_counts.h"
#endif
#include NV_LAB_GFX_SOURCE
#ifdef NV_LAB_NO_RING
#define gfx_lab_vidro_identidade(a,b) ((void)0)
#endif
#include "dados.h"
#include <assert.h>
enum { W=1920,H=1080,BYTES=W*H*4,FRAMES=18 };
static GfxMini targets[3];
static void draw(int ring,int frame,int kind){
 gfx_novo_quadro();gfx_sem_recorte();
 glClearColor(0,0,0,kind==2?0:1);glClear(GL_COLOR_BUFFER_BIT);
 GfxMini *target=&targets[ring==1?frame%3:0];
 if(frame%6==0)gfx_vidro_sujar();
#ifdef NV_LAB_FUSED_CLEAR
 if(ring==2&&kind!=2&&gfx_composicao_estavel())gfx_mini_comecar_opaco(target,0,0,1280.f/W);
 else
#endif
 gfx_mini_comecar(target,0,0,1280.f/W);
 gfx_vidro_fora_do_hash(1);
 gfx_cor((GfxRect){0,0,W,H},0,.08f,.12f,.19f,kind==2?.5f:1);
 for(int i=0;i<12;i++){
  float x=25+(i%6)*320+frame*.4f;
  gfx_cor((GfxRect){x,70+(i/6)*480,270,430},.07f,.15f+i*.02f,.24f,.35f,.72f);
 }
 gfx_vidro_fora_do_hash(0);gfx_mini_terminar();
 gfx_lab_vidro_identidade(target->tex,targets[0].tex);
 gfx_mini_desenhar(target,(GfxRect){0,0,W,H},0,kind==2?.63f:1);
 gfx_lab_vidro_identidade(0,0);
 if(kind==3)gfx_recorte(170,180,1100,620);
 if(kind)gfx_vidro((GfxRect){160+(kind==4?frame*3:0),180,1600,720},.07f,GFX_VIDRO_PAINEL,.1f,.8f,1);
 gfx_sem_recorte();
 if(kind==5)gfx_furo((GfxRect){200,200,600,400});
 gfx_ambiente_descarregar();
#ifndef NV_LAB_BENCH
 assert(glGetError()==GL_NO_ERROR);
#endif
}
int main(int argc,char **argv){
 assert(argc==2);setvbuf(stdout,NULL,_IOLBF,0);
 setenv("NUVIO_DADOS",argv[1],1);dados_iniciar(NULL);ajustes_dir(argv[1]);
 setenv("NUVIO_SHOT_VIDRO_FOSCO","1",1);setenv("NUVIO_SHOT_VIDRO_QUAL","2",1);ajustes_teste_vidro_env();
 assert(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER)==0);
 SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,2);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,1);
 SDL_Window *window=SDL_CreateWindow("isolated layer comparison",0,0,64,64,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
 assert(window&&SDL_GL_CreateContext(window));
 GfxMini output={0};assert(gfx_mini_alvo(&output,W,H));
 glBindFramebuffer(GL_FRAMEBUFFER,output.fbo);glViewport(0,0,W,H);gfx_tamanho_alvo(W,H);assert(gfx_iniciar());
 for(int i=0;i<3;i++)assert(gfx_mini_alvo(&targets[i],1280,720));
 unsigned char *base=malloc((size_t)BYTES*FRAMES),*read=malloc(BYTES);assert(base&&read);
 const char *names[]={"opaque-layer","glass","partial-opacity","scissored-glass","moving-glass","video-hole"};
 for(int kind=0;kind<6;kind++){
  int captures[FRAMES],passes[FRAMES],sumCaptures=0,ringCaptures=0;
  for(int variant=0;variant<2;variant++){
   gfx_vidro_sujar();
#ifdef NV_LAB_FUSED_CLEAR
   int mode=variant?2:0;
#else
   int mode=variant;
#endif
   for(int f=0;f<FRAMES*3;f++)draw(mode,f%FRAMES,kind);
   gfx_vidro_sujar();
   for(int f=0;f<FRAMES;f++){
    draw(mode,f,kind);
    glReadPixels(0,0,W,H,GL_RGBA,GL_UNSIGNED_BYTE,variant?read:base+(size_t)f*BYTES);
    assert(glGetError()==GL_NO_ERROR);
    if(!variant){captures[f]=gfx_vidro_capturas;passes[f]=gfx_vidro_passadas;sumCaptures+=captures[f];}
    else{assert(!memcmp(read,base+(size_t)f*BYTES,BYTES));assert(captures[f]==gfx_vidro_capturas);assert(passes[f]==gfx_vidro_passadas);ringCaptures+=gfx_vidro_capturas;}
   }
  }
  printf("PASS: %s frames=%d changed_rgba_bytes=0 captures=%d/%d same_blur_passes=1\n",names[kind],FRAMES,sumCaptures,ringCaptures);
 }
 for(int i=0;i<3;i++)gfx_mini_liberar(&targets[i]);
 free(base);free(read);gfx_encerrar();gfx_mini_liberar(&output);SDL_Quit();return 0;
}
