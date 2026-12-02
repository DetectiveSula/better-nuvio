// Real font/cache regression: TV text, fixed release badge, mode changes.
#define NV_TV_READABILITY_TEST
#define layout_modo_mobile readability_mobile
static int mobile;
int readability_mobile(void) { return mobile; }
#include "../src/text.c"
#include <assert.h>
int main(void) {
  SDL_SetHint("SDL_MAC_BACKGROUND_APP", "1");
  assert(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) == 0);
  SDL_Window *w = SDL_CreateWindow("TV text regression", 0, 0, 64, 64,
                                  SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
  assert(w && SDL_GL_CreateContext(w));
  gfx_tamanho_alvo(1920,1080); assert(gfx_iniciar());
  assert(txt_iniciar("deploy/app",1));
  txt_novo_quadro();
  assert(fabsf(corpoAtual(TXT_BODY) / ESTILOS[TXT_BODY].corpo - 1.12f) < .001f);
  assert(fabsf(corpoAtual(TXT_HERO_SIN) / ESTILOS[TXT_HERO_SIN].corpo - 1.17f) < .001f);
  assert(corpoAtual(TXT_RELEASE_FIXED) == 21);
  assert(corpoAtual(TXT_LEG_100) == ESTILOS[TXT_LEG_100].corpo);
  TxtLinha tv = txt_linha(TXT_CAPTION2,"22m remaining",255,255,255,255);
  assert(tv.tex);
  for (int i=0;i<100;i++) {
    txt_novo_quadro(); int before=txt_rasterizadas;
    TxtLinha l=txt_linha(TXT_CAPTION2,"22m remaining",255,255,255,255);
    assert(l.tex==tv.tex && txt_rasterizadas==before);
  }
  mobile=1; txt_novo_quadro();
  assert(corpoAtual(TXT_CAPTION2)==ESTILOS[TXT_CAPTION2].corpo);
  TxtLinha phone=txt_linha(TXT_CAPTION2,"22m remaining",255,255,255,255);
  assert(phone.tex && phone.w<tv.w && phone.h<tv.h);
  mobile=0; txt_novo_quadro();
  TxtLinha again=txt_linha(TXT_CAPTION2,"22m remaining",255,255,255,255);
  assert(again.w==tv.w && again.h==tv.h);
  txt_tv_ampliar(0); txt_novo_quadro();
  assert(corpoAtual(TXT_HERO_SIN)==ESTILOS[TXT_HERO_SIN].corpo);
  assert(corpoAtual(TXT_DET_BOTAO)==ESTILOS[TXT_DET_BOTAO].corpo);
  TxtLinha original=txt_linha(TXT_CAPTION2,"22m remaining",255,255,255,255);
  for(int i=0;i<100;i++) {
    txt_tv_ampliar(0); txt_novo_quadro(); int before=txt_rasterizadas;
    TxtLinha l=txt_linha(TXT_CAPTION2,"22m remaining",255,255,255,255);
    assert(l.tex==original.tex && txt_rasterizadas==before);
  }
  txt_tv_ampliar(1); txt_novo_quadro();
  assert(corpoAtual(TXT_HERO_SIN)>ESTILOS[TXT_HERO_SIN].corpo);
  puts("PASS Home/Details original sizes, stable screen policy, other TV screens retained");
  puts("PASS TV 12%/17%, fixed New Episode/subtitles, 100 cached frames, TV/mobile/TV");
  txt_encerrar(); return 0;
}
