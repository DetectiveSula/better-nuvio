/* Actual cache and border function extracted from text.c, with a fake GPU.
 * Validates bounded resources, admission, eviction and failure paths under ASan. */
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
typedef unsigned GLuint;
typedef struct {GLuint tex;int w,h,pw,ph;} TxtLinha;
typedef struct {GLuint fbo,tex;int w,h;} GfxMini;
typedef struct {float x,y,w,h;} GfxRect;
#define MAX_LINHAS 512
static struct {int ocupado;TxtLinha linha;} cache[MAX_LINHAS];
static unsigned long bordaRevisao;
static unsigned long quadroTxt=1;
static unsigned stamps,composites,allocations,live,stable=1,failAlloc;
static void *buffers[32];static unsigned next=1;
#define ESC_T 1.0f
static void camadaAtualizar(void){}
static float gfx_px_por_unidade(void){return 1;}
static int gfx_composicao_estavel(void){return stable;}
static void gfx_mini_liberar(GfxMini *m){if(m->tex){free(buffers[m->tex]);buffers[m->tex]=NULL;live--;}memset(m,0,sizeof *m);}
static int gfx_mini_alvo(GfxMini *m,int w,int h){
 if(m->tex&&m->w==w&&m->h==h)return 1;
 gfx_mini_liberar(m);if(failAlloc)return 0;
 unsigned id=0;for(unsigned i=1;i<32;i++)if(!buffers[i]){id=i;break;}assert(id);
 buffers[id]=malloc((size_t)w*h*4);assert(buffers[id]);m->tex=m->fbo=id;m->w=w;m->h=h;allocations++;live++;next++;return 1;
}
static void gfx_mini_comecar(GfxMini *m,float x,float y,float e){(void)x;(void)y;(void)e;assert(m->tex&&buffers[m->tex]);}
static void gfx_mini_terminar(void){}
static void gfx_mini_desenhar(const GfxMini *m,GfxRect r,float radius,float alpha){(void)r;(void)radius;(void)alpha;assert(m->tex&&buffers[m->tex]);composites++;}
static void txt_desenhar_alpha(TxtLinha b,float x,float y,float a){(void)b;(void)x;(void)y;(void)a;stamps++;}
#include "outline_actual.inc"
static size_t retained(void){size_t n=0;for(int i=0;i<BORDA_CACHE_N;i++)n+=(size_t)bordaCache[i].mini.w*bordaCache[i].mini.h*4;return n;}
int main(void){
 TxtLinha line={100,400,50,400,50};cache[0].ocupado=1;cache[0].linha=line;
 txt_desenhar_borda(line,10,20,1,1);assert(stamps==8&&allocations==1&&composites==1);
 quadroTxt++;txt_desenhar_borda(line,10,20,1,1);assert(stamps==16&&allocations==2);
 quadroTxt++;txt_desenhar_borda(line,10,20,1,.25f);assert(stamps==16&&allocations==2&&composites==3);
 bordaRevisao++;quadroTxt++;txt_desenhar_borda(line,10,20,1,1);assert(stamps==24);
 for(int i=0;i<12;i++){
  quadroTxt++;txt_desenhar_borda(line,10+i,20,1,1);
  quadroTxt++;txt_desenhar_borda(line,10+i,20,1,1);
 }assert(live<=BORDA_CACHE_N+1&&retained()<=BORDA_CACHE_BYTES);
 unsigned movingStamps=stamps,movingAllocations=allocations;
 for(int i=0;i<20;i++){quadroTxt++;txt_desenhar_borda(line,100+i,20,1,1);}
 assert(stamps==movingStamps+20*8&&allocations==movingAllocations);
 stable=0;unsigned before=stamps;txt_desenhar_borda(line,10,20,1,1);txt_desenhar_borda(line,10,20,1,1);assert(stamps==before+16);stable=1;
 TxtLinha foreign={101,400,50,400,50};before=stamps;quadroTxt++;txt_desenhar_borda(foreign,10,20,1,1);quadroTxt++;txt_desenhar_borda(foreign,10,20,1,1);assert(stamps==before+16);
 bordaCacheLimpar();gfx_mini_liberar(&bordaMini);assert(!live);failAlloc=1;
 before=stamps;quadroTxt++;txt_desenhar_borda(line,10,20,1,1);quadroTxt++;txt_desenhar_borda(line,10,20,1,1);assert(stamps==before+16&&!live);
 failAlloc=0;quadroTxt++;txt_desenhar_borda(line,10,20,1,1);assert(live==1);assert(retained()<=BORDA_CACHE_BYTES);
 /* Oversized layers use the original scratch path, never lower resolution. */
 TxtLinha huge={102,2000,300,2000,300};cache[1].ocupado=1;cache[1].linha=huge;
 before=stamps;quadroTxt++;txt_desenhar_borda(huge,10,20,1,1);quadroTxt++;txt_desenhar_borda(huge,10,20,1,1);assert(stamps==before+16&&retained()<=BORDA_CACHE_BYTES);
 bordaCacheLimpar();gfx_mini_liberar(&bordaMini);assert(!live);
 puts("PASS: actual outline reuse, alpha-only changes, revision, LRU, foreign textures, state fallback, allocation failure and 2 MiB cap");return 0;
}
