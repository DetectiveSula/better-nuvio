// Actual cached glass over dark, white and high-contrast backgrounds. No TV.
#include "gfx.h"
#include "ajustes.h"
#include "text.h"
#include "tex_cache.h"
#include "plrui.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static GLuint fbo,tex;static unsigned char pixels[1920*1080*4];
static double linear(double x){return x<=.04045?x/12.92:pow((x+.055)/1.055,2.4);}
static double sample(int x,int y){unsigned char *p=pixels+((1080-y)*1920+x)*4;return .2126*linear(p[0]/255.)+.7152*linear(p[1]/255.)+.0722*linear(p[2]/255.);}
static void draw(int scene,int labels){
 gfx_novo_quadro();glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
 float c=scene==0?.04f:1;gfx_cor((GfxRect){0,0,1920,1080},0,c,c,c,1);
 if(scene==2)for(int k=0;k<12;k++)gfx_cor((GfxRect){k*160,0,80,1080},0,.02f,.08f,.18f,1);
 gfx_vidro_folha((GfxRect){100,140,500,780},.05f,1);
 gfx_vidro_material((GfxRect){700,140,500,780},.05f,GFX_VIDRO_DENS_MODAL,1);
 gfx_chrome((GfxRect){1300,140,500,180},.1f,1);
 gfx_vidro_chip((GfxRect){1300,400,500,140},.1f,.8f,1);
 plrui_linha_foco((GfxRect){1350,690,400,90},18,1);
 if(labels){
  txt_desenhar_alpha(txt_linha(TXT_PAINEL_ITEM,"Sources",245,245,245,255),140,185,1);
  txt_desenhar_alpha(txt_linha(TXT_PAINEL_ITEM,"Settings / Dialog",245,245,245,255),740,185,1);
  txt_desenhar_alpha(txt_linha(TXT_PG_FIM,"Secondary text",214,214,214,255),140,260,1);
  txt_desenhar_alpha(txt_linha(TXT_PG_FIM,"Secondary text",214,214,214,255),740,260,1);
  txt_desenhar_alpha(txt_linha(TXT_PG_FIM,"Overlay / Chrome",235,235,235,255),1340,190,1);
  txt_desenhar_alpha(txt_linha(TXT_PG_FIM,"Cached chip",235,235,235,255),1340,445,1);
  txt_desenhar_alpha(txt_linha(TXT_PG_FIM,"Focused row",245,245,245,255),1390,720,1);
 }
}
int main(int argc,char **argv){assert(argc==3);setvbuf(stdout,NULL,_IOLBF,0);
 SDL_SetHint("SDL_MAC_BACKGROUND_APP","1");assert(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER)==0);IMG_Init(IMG_INIT_PNG);
 SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,2);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,1);
 SDL_Window *w=SDL_CreateWindow("Glass readability",0,0,64,64,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);assert(w&&SDL_GL_CreateContext(w));
 ajustes_dir(getenv("NUVIO_DADOS"));setenv("NUVIO_SHOT_VIDRO_FOSCO","1",1);setenv("NUVIO_SHOT_VIDRO_QUAL","2",1);setenv("NUVIO_SHOT_VIDRO","1",1);ajustes_teste_vidro_env();
 glGenTextures(1,&tex);glBindTexture(GL_TEXTURE_2D,tex);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,1920,1080,0,GL_RGBA,GL_UNSIGNED_BYTE,NULL);glGenFramebuffers(1,&fbo);glBindFramebuffer(GL_FRAMEBUFFER,fbo);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,tex,0);assert(glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE);
 glViewport(0,0,1920,1080);gfx_tamanho_alvo(1920,1080);assert(gfx_iniciar());assert(txt_iniciar("deploy/app",1));tex_iniciar(64);
 for(int scene=0;scene<3;scene++){
  gfx_vidro_sujar();for(int warm=0;warm<30;warm++)draw(scene,0);glFinish();glReadPixels(0,0,1920,1080,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
  double worst=0;for(int y=340;y<820;y+=80)for(int x=160;x<540;x+=80){double v=sample(x,y);if(v>worst)worst=v;}
  double contrast=(linear(214./255)+.05)/(worst+.05);
  printf("CONTRAST scene=%d secondary=%.3f background_luminance_max=%.5f\n",scene,contrast,worst);
  if(!strcmp(argv[2],"after"))assert(contrast>=4.5);
  long caps=0,passes=0,rects=0;for(int k=0;k<60;k++){draw(scene,1);caps+=gfx_vidro_capturas;passes+=gfx_vidro_passadas;rects+=gfx_n_rect;}
  printf("WORK scene=%d captures=%ld passes=%ld primitives=%ld frames=60\n",scene,caps,passes,rects);
  glFinish();glReadPixels(0,0,1920,1080,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
  SDL_Surface *image=SDL_CreateRGBSurfaceWithFormat(0,1920,1080,32,SDL_PIXELFORMAT_RGBA32);assert(image);
  for(int y=0;y<1080;y++)memcpy((char*)image->pixels+y*image->pitch,pixels+(1079-y)*1920*4,1920*4);
  char file[1000];snprintf(file,sizeof file,"%s/%s-%d.png",argv[1],argv[2],scene);assert(!IMG_SavePNG(image,file));SDL_FreeSurface(image);
 }
 assert(glGetError()==GL_NO_ERROR);txt_encerrar();gfx_encerrar();SDL_Quit();puts("PASS cached glass readability scenes");return 0;
}
