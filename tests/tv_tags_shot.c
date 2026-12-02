// Production CW/Family tag renderer on bright local artwork, no accounts/network.
#define familia_cartao_do_perfil fixture_card
#define familia_desenhar_cartao fixture_family_draw
#define familia_perfil_do_item fixture_family_profile
#ifndef TAG_FAMILY_SOURCE
#define TAG_FAMILY_SOURCE "../src/familia_ui.c"
#endif
#include TAG_FAMILY_SOURCE
#undef familia_cartao_do_perfil
#include "dados.h"
#include <SDL2/SDL_image.h>
#include <assert.h>
static FamCartao sample;
int fixture_card(int perfil, FamCartao *out) { (void)perfil; *out=sample; return 1; }
static void save(const char *path) {
  SDL_Surface *s=SDL_CreateRGBSurfaceWithFormat(0,1920,1080,32,SDL_PIXELFORMAT_RGBA32);
  unsigned char *pixels=malloc(1920*1080*4);
  glReadPixels(0,0,1920,1080,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
  for(int y=0;y<1080;y++) memcpy((char*)s->pixels+y*s->pitch,pixels+(1079-y)*1920*4,1920*4);
  assert(SDL_SaveBMP(s,path)==0); SDL_FreeSurface(s); free(pixels);
}
int main(int argc,char **argv) {
  assert(argc==2); SDL_SetHint("SDL_MAC_BACKGROUND_APP","1");
  assert(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER)==0); IMG_Init(IMG_INIT_JPG|IMG_INIT_PNG);
  SDL_Window *win=SDL_CreateWindow("TV tag comparison",0,0,1920,1080,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
  assert(win && SDL_GL_CreateContext(win)); glViewport(0,0,1920,1080);
  gfx_tamanho_alvo(1920,1080); assert(gfx_iniciar());
  gfx_icones_dir("deploy/app/art"); assert(txt_iniciar("deploy/app",1));
  dados_iniciar("deploy/app/art"); ajustes_iniciar(); tex_iniciar(16);
  CatItem ci={0}; strcpy(ci.titulo,"The Devil Wears Prada 2"); strcpy(ci.tipo,"movie");
  strcpy(ci.socialSlug,"familia:2"); ci.progresso=37; ci.restanteMin=82;
  sample.perfil=2; strcpy(sample.nome,"Alexandra"); strcpy(sample.cor,"#35435b");
  strcpy(sample.tipo,"series"); sample.temporada=2; sample.episodio=5;
  sample.pct=37; sample.restanteMin=22; sample.quandoMs=(long long)time(NULL)*1000-10800000;
  int last=0;
  for(int frame=0;frame<100;frame++) {
    txt_novo_quadro(); tex_novo_quadro(); tex_bombear(8); gfx_novo_quadro();
    glClearColor(.07,.08,.1,1); glClear(GL_COLOR_BUFFER_BIT); last=txt_rasterizadas;
    txt_desenhar(txt_linha(TXT_HEADLINE,"Continue Watching",245,245,248,255),80,50);
    const char *labels[]={"1h 22m remaining","Airs in 3 Days","Next Up"};
    for(int c=0;c<3;c++) badge_desenhar(80+c*620,118,labels[c],BADGE_NEUTRO,1);
    // This fixed region must be pixel-identical before/after.
    badge_desenhar(80,190,"New Episode",BADGE_NOVO_EPISODIO,1);
    badge_desenhar(700,190,"New Season",BADGE_NOVA_TEMPORADA,1);
    txt_desenhar(txt_linha(TXT_HEADLINE,"Family Watching",245,245,248,255),80,292);
    GLuint art=tex_obter_larg("deploy/app/art/07.jpg",520);
    for(int c=0;c<3;c++) {
      GfxRect r={80+c*620,370,520,292};
      if(art) {gfx_tex_aspect_atual=tex_aspecto("deploy/app/art/07.jpg");gfx_rect(r,art,GFX_ARTE,0,0,0,.06,1,1,1,1);}
      else gfx_cor(r,.06,.9,.9,.85,1);
      sample.estado=c==1?FAM_VISTO:FAM_EM_CURSO; sample.aoVivo=c==2;
      fixture_family_draw(&ci,r,.06,0);
    }
    txt_desenhar(txt_linha(TXT_HEADLINE,"Continue Watching card",245,245,248,255),80,715);
    GfxRect r={80,785,520,292};
    if(art) gfx_rect(r,art,GFX_ARTE,0,0,0,.06,1,1,1,1);
    continuar_desenhar(&ci,r,.06);
    if(frame==99) { assert(txt_rasterizadas==last); save(argv[1]); }
    SDL_GL_SwapWindow(win); SDL_Delay(3);
  }
  printf("PASS tag renderer: 100 frames, warmed rasterizations=%d\n",txt_rasterizadas-last);
  tex_encerrar(); txt_encerrar(); SDL_Quit(); return 0;
}
