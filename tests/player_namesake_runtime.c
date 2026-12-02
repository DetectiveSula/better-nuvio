// Real shared player with a fake video boundary: the live AIO reproduction.
#define main duration_existing_main
#include "player_fonte_duracao.c"
#undef main
#include "perfis.h"
#include "progresso.h"
#include "duracaook.h"
#include "streams.h"

static void setup(void) {
  CatItem c[2] = {{0}}; CatEp ep = {.temporada=3, .episodio=1};
  strcpy(c[0].imdb, "fixture-go"); strcpy(c[1].imdb, "fixture-original");
  for (int i = 0; i < 2; i++) {
    strcpy(c[i].titulo, "Namesake"); strcpy(c[i].tipo, "series");
    strcpy(c[i].meta, i ? "2003" : "2013");
  }
  cat_definir_tudo(c, 2, NULL, 0);
  strcpy(ep.vid, "fixture-go:3:1"); strcpy(ep.duracao, "11 min");
  cat_definir_episodios(0, &ep, 1);
  player_abrir(0, NULL); player_definir_episodio(3, 1);
  player_definir_tentativa(1, 3); dur = 1385;
  player_definir_fonte(video_url_atual());
}
static void unchanged(const ProgRegistro *a, const ProgRegistro *b) {
  ProgRegistro r;
  assert(prog_por_chave("fixture-go_s3e1", &r));
  assert(r.posSeg == a->posSeg && r.durSeg == a->durSeg && r.mutation == a->mutation);
  assert(prog_por_chave("fixture-original_s3e1", &r));
  assert(r.posSeg == b->posSeg && r.durSeg == b->durSeg && r.mutation == b->mutation);
}
int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  ProgRegistro go, original;
  assert(SDL_Init(SDL_INIT_TIMER) == 0); dados_iniciar(""); perfis_definir_ativo(1);
  ling_local_legenda("none");
  assert(prog_gravar_local("fixture-go", 3, 1, 45, 660, 1));
  assert(prog_gravar_local("fixture-original", 3, 1, 90, 1385, 1));
  assert(prog_por_chave("fixture-go_s3e1", &go));
  assert(prog_por_chave("fixture-original_s3e1", &original));
  // UI filtering and automatic selection share the rejection; no source
  // indices move, and a legitimate ID-less alternative stays in the sheet.
  Stream choices[2] = {{0}};
  for (int i = 0; i < 2; i++) {
    strcpy(choices[i].rotulo, "Namesake");
    strcpy(choices[i].url, i ? "https://example.invalid/right.mp4" : "https://example.invalid/wrong.mp4");
    choices[i].altura = 1080; choices[i].mp4 = 1;
  }
  stream_definir_alvo("fixture-go:3:1"); stream_definir_lista(choices, 2);
  stream_folha_abrir(); int visible = stream_folha_n(); assert(visible == 2);
  assert(stream_identidade_rejeitar(0)); assert(!stream_identidade_rejeitar(0));
  assert(stream_folha_n() == visible - 1);
  assert(!stream_filtro_permite(stream_item(0)));
  assert(stream_filtro_permite(stream_item(1)));
  assert(!stream_automatico_disponivel(0));
  SDL_Event back = {.type=SDL_KEYDOWN}; back.key.keysym.sym = SDLK_ESCAPE; stream_folha_evento(&back);
  // A previous title-wide keep preference must not silently approve namesakes.
  duracaook_guardar("", 1, "fixture-go");
  setup(); pos = 202; quadro();
  assert(player_fonte_identidade_rejeitada() && !ativo && player_fonte_falhou());
  assert(!player_janela_proximo(0));
  // A second bad ID-less URL must also stop. No one-shot escape hatch.
  player_definir_fonte("https://example.invalid/second.mp4"); pos = 203; quadro();
  assert(player_fonte_identidade_rejeitada() && !ativo);
  player_encerrar(); unchanged(&go, &original);
  // Metadata can arrive between frames, immediately before closing.
  setup();
  CatEp late = {.temporada=3, .episodio=1};
  strcpy(late.vid, "fixture-go:3:1");
  cat_definir_episodios(0, &late, 1); quadro();
  assert(!player_fonte_identidade_rejeitada() && ativo);
  strcpy(late.duracao, "11 min"); cat_definir_episodios(0, &late, 1);
  assert(player_fonte_identidade_rejeitada()); player_encerrar();
  unchanged(&go, &original);
  // An ordinary ID-less source still plays and saves legitimate progress.
  setup(); dur = 660; quadro(); assert(ativo && !player_fonte_identidade_rejeitada());
  for (int i = 0; i < 30; i++) {
    SDL_Delay(100); pos += .1; player_atualizar(.1f, SDL_GetTicks());
  }
  player_encerrar();
  ProgRegistro saved;
  assert(prog_por_chave("fixture-go_s3e1", &saved));
  assert(saved.mutation != go.mutation && saved.durSeg == 660);
  assert(prog_por_chave("fixture-original_s3e1", &saved));
  assert(saved.mutation == original.mutation && saved.posSeg == original.posSeg);
  assert(!player_duracao_longa_incompativel(1320, 660)); // exact double
  assert(!player_duracao_longa_incompativel(1385, 0)); // no metadata
  assert(!player_duracao_longa_incompativel(720, 660));
  puts("PASS: namesake runtime rejection, repeated sources, history preservation and ID-less compatibility");
  return 0;
}
