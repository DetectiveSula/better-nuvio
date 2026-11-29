// CAPTURAS DO WATCH TOGETHER (juntos.c / juntosui.c), sem rede: o cartao da
// Familia ao vivo pelo desenho DE VERDADE (familia_ui.c, com os dados do
// cartao trocados aqui), a ilha "Juntar-se / Abrir titulo" e o que o player
// mostra com a sala aberta, com mensagens da sala entregues por
// juntos_teste_mensagem como se viessem do servidor. Nao entra na suite.
//
//   bash tests/juntos_shot.sh /pasta/de/saida
#define familia_cartao_do_perfil shot_cartao
#include "../src/familia_ui.c"
#undef familia_cartao_do_perfil
#include "juntos.h"
#include "juntosui.h"
#include "dados.h"
#include "gfx.h"
#include "text.h"
#include "tex_cache.h"
#include "layout.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static GLuint fbo;
static const char *saida;

typedef struct { const char *nome, *av, *cor, *tit, *tipo, *arte; int t, e, pct, rest, estado, vivo, horas; } Fam;
static const Fam FAM[] = {
  { "Marina", "", "#B0536A", "The Bear", "series", "deploy/app/art/13.jpg", 3, 4, 0, -1, FAM_EM_CURSO, 1, 0 },
  { "Pedro", "deploy/app/art/elenco/00_0.jpg", "#2F6FE0", "Dune: Part Two", "movie", "deploy/app/art/05.jpg", 0, 0, 40, 70, FAM_EM_CURSO, 0, 0 },
  { "Leo", "", "#6A4C93", "Blade Runner 2049", "movie", "deploy/app/art/11.jpg", 0, 0, 0, -1, FAM_EM_CURSO, 1, 0 },
  { "Ana", "", "#348A7A", "Severance", "series", "deploy/app/art/09.jpg", 2, 3, 0, -1, FAM_VISTO, 0, 3 },
};
int shot_cartao(int perfil, FamCartao *out) {
  const Fam *m = &FAM[perfil - 1];
  memset(out, 0, sizeof *out);
  out->perfil = perfil;
  snprintf(out->nome, sizeof out->nome, "%s", m->nome);
  snprintf(out->avatar, sizeof out->avatar, "%s", m->av);
  snprintf(out->cor, sizeof out->cor, "%s", m->cor);
  snprintf(out->tipo, sizeof out->tipo, "%s", m->tipo);
  out->temporada = m->t; out->episodio = m->e; out->pct = m->pct; out->restanteMin = m->rest;
  out->estado = m->estado;
  out->aoVivo = m->vivo;
  out->quandoMs = m->horas ? ((long long)time(NULL) - m->horas * 3600LL) * 1000LL : 0;
  return 1;
}

static GLuint carregar(const char *c) {
  SDL_Surface *s = IMG_Load(c), *t;
  GLuint tex = 0;
  if (!s) return 0;
  t = SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_ABGR8888, 0);
  SDL_FreeSurface(s);
  glGenTextures(1, &tex);
  glBindTexture(GL_TEXTURE_2D, tex);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glPixelStorei(GL_UNPACK_ROW_LENGTH, t->pitch / 4);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, t->w, t->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, t->pixels);
  glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
  SDL_FreeSurface(t);
  gfx_tex_esquecer(0);
  return tex;
}
static void gravar(const char *nome) {
  unsigned char *pix = malloc(1920 * 1080 * 4);
  SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, 1920, 1080, 32, SDL_PIXELFORMAT_RGBA32);
  char arq[800];
  glReadPixels(0, 0, 1920, 1080, GL_RGBA, GL_UNSIGNED_BYTE, pix);
  for (int y = 0; y < 1080; y++)
    memcpy((char *)s->pixels + y * s->pitch, pix + (1079 - y) * 1920 * 4, 1920 * 4);
  snprintf(arq, sizeof arq, "%s/%s.png", saida, nome);
  assert(IMG_SavePNG(s, arq) == 0);
  SDL_FreeSurface(s);
  free(pix);
  printf("captura: %s\n", arq);
}
static void comecar(void) {
  txt_novo_quadro();
  tex_novo_quadro();
  tex_bombear(64);
  gfx_novo_quadro();
  glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  glViewport(0, 0, 1920, 1080);
  gfx_sem_recorte();
  glClearColor(NV_COR_FUNDO_R, NV_COR_FUNDO_G, NV_COR_FUNDO_B, 1);
  glClear(GL_COLOR_BUFFER_BIT);
}

// A fileira "Family Watching" da Home (titulo + cartoes deitados 16:9), com o
// mesmo desenho de arte que home.c faz por baixo do familia_desenhar_cartao.
static void fileira(int foco) {
  float w = familia_estilo_largura(0) * gfx_poster_k(), h = familia_estilo_altura(0) * gfx_poster_k();
  float raio = ajustes_raio_poster_px() / h;
  TxtLinha t = txt_linha(TXT_ROW_TITULO, i18n("Família assistindo"), 246, 246, 250, 255);
  txt_desenhar(t, 104, 300);
  for (int i = 0; i < 4; i++) {
    GfxRect r = { 104 + i * (w + 20), 356, w, h };
    GLuint a = tex_obter_larg(FAM[i].arte, r.w);
    CatItem ci;
    if (a) { gfx_card_forcar_cover_atual = 1; gfx_tex_aspect_atual = tex_aspecto(FAM[i].arte);
             gfx_rect(r, a, GFX_CARD, 0, 0, 0, raio, 0, 0, 0, 1);
             gfx_tex_aspect_atual = 0; gfx_card_forcar_cover_atual = 0; }
    memset(&ci, 0, sizeof ci);
    snprintf(ci.socialSlug, sizeof ci.socialSlug, "familia:%d", i + 1);
    snprintf(ci.titulo, sizeof ci.titulo, "%s", FAM[i].tit);
    familia_desenhar_cartao(&ci, r, raio, i == foco ? 1.0f : 0.0f);
    if (i == foco) gfx_vidro_cartao(r, raio, 1, 1);
  }
}

static GLuint arte;
static void player(void) {
  gfx_tex_aspect_atual = 16.0f / 9.0f;
  gfx_rect((GfxRect){ 0, 0, 1920, 1080 }, arte, GFX_CARD, 0, 0, 0, 0, 0, 0, 0, 1);
  gfx_tex_aspect_atual = 0;
  juntosui_player_desenhar(SDL_GetTicks());
}

typedef void (*Cena)(void);
static void cena(const char *nome, Cena c, int n) {
  for (int i = 0; i < n; i++) { comecar(); c(); juntos_quadro(SDL_GetTicks()); SDL_Delay(6); }
  gravar(nome);
}
static void cenaFileira(void) { fileira(0); }
static void cenaRepouso(void) { fileira(1); }
static void cenaEscolha(void) { fileira(0); juntosui_escolha_desenhar(SDL_GetTicks()); }

static const char *SALA =
  "{\"t\":\"sala\",\"seq\":3,\"s\":%lld,\"rel\":{\"ep\":\"tt7660850:3:4\",\"estado\":\"%s\",\"pos0\":812,"
  "\"t0\":%lld%s},\"membros\":["
  "{\"id\":\"nuvio:a\",\"nome\":\"Henrique\",\"st\":\"tocando\",\"anf\":false,\"on\":true},"
  "{\"id\":\"nuvio:a:2\",\"nome\":\"Marina\",\"st\":\"tocando\",\"anf\":true,\"on\":true,\"cel\":true},"
  "{\"id\":\"nuvio:a:3\",\"nome\":\"Pedro\",\"av\":\"deploy/app/art/elenco/00_0.jpg\",\"st\":\"tocando\",\"anf\":false,\"on\":true},"
  "{\"id\":\"nuvio:a:4\",\"nome\":\"Sam\",\"st\":\"%s\",\"anf\":false,\"on\":true},"
  "{\"id\":\"nuvio:a:5\",\"nome\":\"Ana\",\"st\":\"tocando\",\"anf\":false,\"on\":true%s}],"
  "\"cfg\":{\"titulo\":\"The Bear\",\"espera\":20}}";

static void sala(const char *estado, const char *extraRel, const char *stSam, const char *extraAna, long long t0) {
  char m[2000];
  long long agora = (long long)time(NULL) * 1000LL;
  snprintf(m, sizeof m, SALA, agora, estado, t0 ? t0 : agora, extraRel, stSam, extraAna);
  juntos_teste_mensagem(m);
}

int main(int argc, char **argv) {
  saida = argc > 1 ? argv[1] : "/tmp";
  const char *dir = getenv("NUVIO_DADOS");
  assert(dir && *dir);
  dados_iniciar(dir);
  dados_gravar("ajustes.txt", "idioma 1\nvidroLocal 2\nselected_theme 1\nfriendsRowStyleLocal 0\n");
  ajustes_iniciar();
  ajustes_dir(dir);
  assert(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) == 0);
  IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
  SDL_SetHint("SDL_MAC_BACKGROUND_APP", "1");
  SDL_Window *w = SDL_CreateWindow("juntos", 0, 0, 1920, 1080, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
  assert(w && SDL_GL_CreateContext(w));
  GLuint cor;
  glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  glGenTextures(1, &cor); glBindTexture(GL_TEXTURE_2D, cor);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1920, 1080, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, cor, 0);
  assert(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
  gfx_tamanho_alvo(1920, 1080);
  assert(gfx_iniciar());
  assert(txt_iniciar("deploy/app", 1));
  tex_iniciar(128);
  gfx_icones_dir("deploy/app/art");
  arte = carregar("deploy/app/art/07.jpg");
  assert(arte);
  juntos_iniciar();

  // Home: o cartao ao vivo em foco (Join no lugar do selo), em repouso, e OK.
  cena("02-familia-repouso", cenaRepouso, 160);
  cena("01-familia-join", cenaFileira, 40);   // por ultimo: a ilha ancora no cartao em foco
  juntosui_escolha_abrir("0123456789abcdef0123456789abcdef", "Marina", "", "familia:1", "The Bear", "S3 E4", 0);
  cena("03-familia-escolha", cenaEscolha, 30);
  { SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_KEYDOWN;
    e.key.keysym.sym = SDLK_RIGHT; assert(juntosui_escolha_evento(&e));
    e.key.keysym.sym = SDLK_RETURN; assert(juntosui_escolha_evento(&e));
    int idx = -1; assert(!juntosui_escolha_aberta() && juntosui_pediu_titulo(&idx) && idx == 0); }

  // Player com a sala: tocando + reacoes; esperando o Sam; alcancando.
  juntos_teste_sala("nuvio:a", 0);
  juntos_teste_player(812);
  sala("tocando", "", "tocando", "", 0);
  juntos_teste_mensagem("{\"t\":\"reacao\",\"de\":\"nuvio:a:5\",\"k\":\"susto\"}");
  SDL_Delay(300);
  juntos_teste_mensagem("{\"t\":\"reacao\",\"de\":\"nuvio:a:3\",\"k\":\"coracao\"}");
  SDL_Delay(300);
  juntos_teste_mensagem("{\"t\":\"reacao\",\"de\":\"nuvio:a:2\",\"k\":\"risada\"}");
  assert(juntos_n_membros() == 5);
  cena("04-player-sala", player, 20);
  // Opcao B (dono, 29/11/2026): CIMA com os controles escondidos abre as reacoes.
  juntosui_reacao_abrir();
  { SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_KEYDOWN;
    e.key.keysym.sym = SDLK_RIGHT; assert(juntosui_reacao_evento(&e));
    e.key.keysym.sym = SDLK_RIGHT; assert(juntosui_reacao_evento(&e)); }
  cena("07-player-reagir", player, 20);
  { SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_KEYDOWN;
    e.key.keysym.sym = SDLK_ESCAPE; assert(juntosui_reacao_evento(&e)); assert(!juntosui_reacao_aberta()); }
  { char prazo[96];
    snprintf(prazo, sizeof prazo, ",\"esperando\":[\"nuvio:a:4\"],\"prazo\":%lld", (long long)time(NULL) * 1000LL + 18000);
    sala("esperando", prazo, "carregando", "", 0); }
  { char n[64]; int s, tot; assert(juntos_esperando(n, sizeof n, &s, &tot) && !strcmp(n, "Sam") && s > 15 && tot == 20); }
  cena("05-player-esperando", player, 20);
  // Esta TV (Henrique) 6 s atras do grupo, depois de um buffer longo.
  sala("tocando", "", "tocando", ",\"alc\":true", (long long)time(NULL) * 1000LL - 10000);
  juntos_teste_player(812 + 10 - 6);
  assert(juntos_atraso() > 5.0);
  cena("06-player-alcancando", player, 20);
  return 0;
}
