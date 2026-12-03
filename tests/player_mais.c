// TV player row (owner, 3 Dec 2026, "option A" under the bar, like regular
// Nuvio): Play, Next episode, Subtitles & audio, Sources, Episodes, More
// options. More swaps the row for Back, Play from beginning, Aspect ratio and
// In this episode; Back (button or key) and hiding the controls bring the main
// row back. Up/Down: row -> bar -> (skip / info), bar -> row -> hidden.
#include "video.h"
static int larguraTeste(void) { return 1920; }
#define video_largura larguraTeste
#include "../src/player.c"
#undef video_largura
#include <assert.h>

static int tem(const PlrAcao *a, int n, int id) {
  for (int i = 0; i < n; i++) if (a[i].id == id) return 1;
  return 0;
}
static void tecla(SDL_Keycode k) {
  SDL_Event e = {0}; e.type = SDL_KEYDOWN; e.key.keysym.sym = k;
  player_evento(&e);
  e.type = SDL_KEYUP; player_evento(&e);
}
static void emPe(void) {
  aberto = visivel = 1; entrada = anim = cheio = fileira = 1;
  barraFoco = 0; skipFoco = 0; infoAberto = 0; ultimoInput = SDL_GetTicks();
}

int main(void) {
  SDL_SetHint("SDL_MAC_BACKGROUND_APP", "1");
  assert(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) == 0);
  comVideo = 0; canalSessao = 0; duracaoSeg = 3600; posSeg = 100;
  epT = 1; epE = 3;   // a series episode
  emPe();
  assert(transporteApple());

  // Main row: Play first, More options last; the extras are not on it.
  PlrAcao a[PLR_NBTNS]; int n = transporteAcoes(a);
  assert(a[0].id == PLR_PLAY && a[n - 1].id == PLR_MAIS);
  assert(tem(a, n, PLR_PROXIMO) && tem(a, n, PLR_CC) && tem(a, n, PLR_FONTES));
  assert(!tem(a, n, PLR_REINICIAR) && !tem(a, n, PLR_ASPECTO) &&
         !tem(a, n, PLR_NESTE) && !tem(a, n, PLR_AUDIO));
  assert(!strcmp(rotuloBotao(PLR_MAIS), "Mais opções") && !strcmp(iconeBotao(PLR_MAIS), "aj_ellipsis"));

  // More options swaps the row in place.
  botao = PLR_MAIS; assert(ativarBotao(PLR_MAIS, 0));
  assert(maisAberto);
  n = transporteAcoes(a);
  assert(n == 4 && a[0].id == PLR_MAIS_VOLTAR && a[1].id == PLR_REINICIAR &&
         a[2].id == PLR_ASPECTO && a[3].id == PLR_NESTE);
  assert(botao == PLR_REINICIAR || botao == PLR_ASPECTO);
  assert(!strcmp(rotuloBotao(PLR_MAIS_VOLTAR), "Voltar"));

  // The Back KEY closes More first, with focus back on More options.
  tecla(SDLK_ESCAPE);
  assert(!maisAberto && botao == PLR_MAIS && visivel && !saindo);

  // The Back BUTTON does the same.
  assert(ativarBotao(PLR_MAIS, 0) && maisAberto);
  botao = PLR_MAIS_VOLTAR; assert(ativarBotao(PLR_MAIS_VOLTAR, 0));
  assert(!maisAberto && botao == PLR_MAIS);

  // Hiding the controls closes More too.
  assert(ativarBotao(PLR_MAIS, 0) && maisAberto);
  esconderControles();
  assert(!maisAberto && botao == PLR_MAIS);

  // A film: no Next episode / Episodes / In this episode.
  epT = -1; epE = 0; emPe();
  n = transporteAcoes(a);
  assert(!tem(a, n, PLR_PROXIMO) && a[n - 1].id == PLR_MAIS);
  assert(ativarBotao(PLR_MAIS, 0));
  n = transporteAcoes(a);
  assert(!tem(a, n, PLR_NESTE) && a[0].id == PLR_MAIS_VOLTAR);
  esconderControles();

  // Up/Down with the row UNDER the bar.
  emPe(); botao = PLR_PLAY;
  tecla(SDLK_UP);   assert(visivel && barraFoco);    // row -> bar
  tecla(SDLK_DOWN); assert(visivel && !barraFoco);   // bar -> row
  tecla(SDLK_DOWN); assert(!visivel);                // row -> hidden

  // Channels and phones keep their own rows (no More options).
  transporteClassico = 1; emPe(); epT = 1; epE = 3;
  n = transporteAcoes(a);
  assert(!tem(a, n, PLR_MAIS) && tem(a, n, PLR_REINICIAR));
  SDL_Quit();
  puts("PASS: TV row (option A), More options swap, Back key/button, Up/Down under the bar");
  return 0;
}
