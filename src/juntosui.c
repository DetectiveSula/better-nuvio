// WATCH TOGETHER — desenho e teclas (ver juntosui.h). Material: a "ilha" dos
// modais (ctxmenu.c ilhaCtx) e as pilulas de botao de confirmacao; rostos de
// svd_avatar, o mesmo das fileiras sociais.
#include "juntosui.h"
#include "juntos.h"
#include "juntos_sync.h"
#include "ajustes.h"
#include "idioma.h"
#include "idiomacod.h"
#include "layout.h"
#include "pausao.h"
#include "player.h"
#include "plrui.h"
#include "ponteiro.h"
#include "svdesenho.h"
#include "text.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

// ---------------------------------------------------------------- pecas
static void ilha(GfxRect p, float raioPx, float a) {
  const int vid = ajustes_vidro();
  float raio = raioPx / (p.h < p.w ? p.h : p.w);
  gfx_sombra_sob((GfxRect){ p.x - 18.0f, p.y - 8.0f, p.w + 36.0f, p.h + 40.0f }, 1.0f, 0, 0.5f,
                 0, 0, 0, .42f * a, p, raioPx, vid ? 0.0f : .98f * a);
  if (vid) gfx_vidro_folha(p, raio, a);
  else gfx_cor(p, raio, .071f, .075f, .086f, .98f * a);
  if (!vid) gfx_luz_canto(p, raio, p.w * .25f, -p.h * .25f, p.w * .9f, 1, 1, 1, .04f * a);
}
static void kicker(const char *t, float x, float y, float a) {
  char up[160];
  idioma_maiusc_em(ajustes_idioma(), up, sizeof up, t);
  txt_tracking(TXT_MINI, up, 243, 242, 239, x, y, .45f * a, 2.1f);
}
// A pilula de botao das confirmacoes (ctxmenu.c botaoConf), com icone opcional.
static float botaoW(const char *rot, const char *ic) {
  return (float)txt_largura(TXT_HERO_META, rot) + 56.0f + (ic ? 34.0f : 0.0f);
}
static float botao(float x, float y, float h, const char *rot, const char *ic, float f, float a) {
  float icw = ic ? 34.0f : 0.0f;
  GfxRect r = { x, y, botaoW(rot, ic), h };
  int c = f > 0.5f ? ajustes_tinta_foco() : 243;
  if (ajustes_vidro()) gfx_cor(r, .5f, 1, 1, 1, .08f * (1.0f - f) * a);
  else gfx_cor(r, .5f, .125f, .13f, .153f, (1.0f - f) * a);
  if (f > 0.01f) {
    if (ajustes_vidro()) gfx_vidro_pilula_cheia(r, .5f, f, a);
    else { float ar, ag, ab; ajustes_acento(&ar, &ag, &ab); gfx_cor(r, .5f, ar, ag, ab, f * a); }
  }
  if (ic) gfx_icone((GfxRect){ x + 26.0f, y + (h - 26.0f) * .5f, 26, 26 }, ic, c / 255.f, c / 255.f, c / 255.f, a);
  { TxtLinha t = txt_linha(TXT_HERO_META, rot, c, c, c, 255);
    txt_desenhar_alpha(t, r.x + 28.0f + icw, r.y + (h - t.h) * 0.5f, (f > 0.5f ? 1.0f : .88f) * a); }
  return r.w;
}

// ---------------------------------------------------------------- escolha
static struct {
  int aberta, foco, pedidoTitulo, indice;
  char sala[40], nome[64], av[320], id[96], titulo[160], linha[64];
  GfxRect ancora;
  Uint32 abriuEm;
} E;
static GfxRect cartaoFoco;

void juntosui_cartao_foco(GfxRect r) { cartaoFoco = r; }

void juntosui_escolha_abrir(const char *sala, const char *nome, const char *avatar, const char *id,
                            const char *titulo, const char *linha, int indiceCatalogo) {
  memset(&E, 0, sizeof E);
  E.aberta = 1;
  E.indice = indiceCatalogo;
  snprintf(E.sala, sizeof E.sala, "%s", sala ? sala : "");
  snprintf(E.nome, sizeof E.nome, "%s", nome ? nome : "");
  snprintf(E.av, sizeof E.av, "%s", avatar ? avatar : "");
  snprintf(E.id, sizeof E.id, "%s", id ? id : "");
  snprintf(E.titulo, sizeof E.titulo, "%s", titulo ? titulo : "");
  snprintf(E.linha, sizeof E.linha, "%s", linha ? linha : "");
  E.ancora = cartaoFoco;
  E.abriuEm = SDL_GetTicks();
}
int juntosui_escolha_aberta(void) { return E.aberta; }
int juntosui_pediu_titulo(int *indice) {
  if (!E.pedidoTitulo) return 0;
  E.pedidoTitulo = 0;
  if (indice) *indice = E.indice;
  return 1;
}
static void escolher(void) {
  E.aberta = 0;
  if (E.foco == 0) juntos_entrar(E.sala, E.nome);
  else E.pedidoTitulo = 1;
}
int juntosui_escolha_evento(const SDL_Event *e) {
  if (!E.aberta) return 0;
  if (e->type == SDL_KEYUP) return 1;
  if (e->type != SDL_KEYDOWN) return 1;
  switch (e->key.keysym.sym) {
    case SDLK_LEFT: E.foco = 0; break;
    case SDLK_RIGHT: E.foco = 1; break;
    case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE: escolher(); break;
    case SDLK_ESCAPE: case SDLK_BACKSPACE: case SDLK_AC_BACK: E.aberta = 0; break;
    default: break;
  }
  return 1;
}

void juntosui_escolha_desenhar(Uint32 agora) {
  char t1[300], b1[120];
  float w = 640, h = 236, x, y, a;
  if (!E.aberta) return;
  a = (float)(agora - E.abriuEm) / 160.0f;
  if (a > 1) a = 1;
  x = E.ancora.w > 0 ? E.ancora.x : (NV_TELA_W - w) * .5f;
  y = E.ancora.w > 0 ? E.ancora.y + E.ancora.h + 22.0f : NV_TELA_H * .55f;
  if (y + h > NV_TELA_H - 24.0f) y = E.ancora.y - h - 22.0f;
  if (x + w > NV_TELA_W - 32.0f) x = NV_TELA_W - 32.0f - w;
  y += (1.0f - a) * 10.0f;
  ilha((GfxRect){ x, y, w, h }, 28.0f, a);
  kicker(i18n("Assistindo agora"), x + 36, y + 30, a);
  svd_avatar((GfxRect){ x + 36, y + 62, 48, 48 }, E.av, E.nome, E.id, a);
  snprintf(t1, sizeof t1, i18n("%s está assistindo %s"), E.nome, E.titulo);
  { TxtLinha l = txt_linha_corta(TXT_ILHA_NOME, t1, 246, 246, 250, 255, w - 136);
    txt_desenhar_alpha(l, x + 100, y + 64, a); }
  { char sub[160];
    snprintf(sub, sizeof sub, "%s%s%s", E.linha, E.linha[0] ? " \xc2\xb7 " : "",
             i18n("você começa no mesmo ponto"));
    TxtLinha l = txt_linha_corta(TXT_ILHA_SUB, sub, 190, 190, 196, 255, w - 136);
    txt_desenhar_alpha(l, x + 100, y + 96, a); }
  snprintf(b1, sizeof b1, i18n("Juntar-se a %s"), E.nome);
  { float bx = x + 36;
    bx += botao(bx, y + 150, 58, b1, "pl_users", E.foco == 0, a) + 14;
    botao(bx, y + 150, 58, i18n("Abrir título"), NULL, E.foco == 1, a); }
}

// ---------------------------------------------------------------- player
static const JtMembro *membroPorId(const char *id) {
  for (int i = 0; i < juntos_n_membros(); i++) {
    const JtMembro *m = juntos_membro(i);
    if (m && !strcmp(m->id, id)) return m;
  }
  return NULL;
}
static void corEstado(const JtMembro *m, float *r, float *g, float *b, int *mostra) {
  *mostra = 1;
  if (m->alc) { *r = .45f; *g = .68f; *b = .98f; return; }   // alcancando
  switch (m->st) {
    case JT_M_CARREGANDO: case JT_M_PROCURANDO: case JT_M_ENTRANDO:
      *r = .949f; *g = .635f; *b = .361f; return;                 // ambar
    case JT_M_SEMFONTE: case JT_M_ERRO: case JT_M_AUSENTE:
      *r = .93f; *g = .38f; *b = .36f; return;
    default: *mostra = 0; *r = *g = *b = 1; return;
  }
}

static void tocouRostos(int a, int b) { (void)a; (void)b; juntosui_reacao_abrir(); }

// Os rostos no canto de cima a direita (mockup 04a): o anel so aparece para
// quem NAO esta assistindo normalmente — ambar no buffer, azul alcancando.
static void rostos(float a) {
  int n = juntos_n_membros();
  // Com os controles (ou a tela de pausa) no ar, o relogio do player ocupa o
  // canto: os rostos descem para baixo dele.
  float d = 52, gap = 10, w, x, y = player_controles_visiveis() || pausao_visivel() ? 108.0f : 48.0f;
  if (n <= 1) return;
  w = n * d + (n - 1) * gap + 40;
  x = NV_TELA_W - 56 - w;
  ilha((GfxRect){ x, y, w, d + 24 }, 38.0f, a);
  // Toque (celular) ou ponteiro: tocar nos rostos abre as reacoes.
  if (ponteiro_ativo()) ponteiro_alvo(x, y, w, d + 24, NULL, tocouRostos, 0, 0);
  for (int i = 0; i < n; i++) {
    const JtMembro *m = juntos_membro(i);
    float cr, cg, cb;
    int mostra;
    GfxRect r = { x + 20 + i * (d + gap), y + 12, d, d };
    if (!m) continue;
    svd_avatar(r, m->av, m->nome, m->id, m->on ? a : a * .45f);
    corEstado(m, &cr, &cg, &cb, &mostra);
    if (mostra) gfx_anel_fora(r, .5f, 2.5f, 3.0f, cr, cg, cb, a);
  }
}

static const char *iconeReacao(const char *k) {
  // Fluent Emoji 3D em cores (tools/emojis-juntos.sh, MIT), com gfx_icone_cor.
  if (!strcmp(k, "risada")) return "jt_cor_risada";
  if (!strcmp(k, "susto")) return "jt_cor_susto";
  if (!strcmp(k, "coracao")) return "jt_cor_coracao";
  if (!strcmp(k, "palmas")) return "jt_cor_palmas";
  if (!strcmp(k, "hein")) return "jt_cor_hein";
  return NULL;
}
// O seletor de reacoes desta TV (juntosui_reacao_*, mais abaixo).
static struct { int aberto, foco; Uint32 abriuEm, ultimaEm; } R;
// Reacoes do celular subindo pela borda direita: rosto + icone, somem em 4 s.
static void reacoes(float a) {
  char de[96], k[16];
  Uint32 idade;
  for (int i = 0; i < 4 && juntos_reacao(i, de, sizeof de, k, sizeof k, &idade); i++) {
    const JtMembro *m = membroPorId(de);
    const char *ic = iconeReacao(k);
    float t = idade / 4200.0f, al, y;
    if (!ic) continue;
    al = t < .1f ? t / .1f : t > .7f ? (1.0f - t) / .3f : 1.0f;
    if (al < 0) al = 0;
    // Com as reacoes desta TV abertas embaixo, a coluna sobe por cima delas.
    y = 900.0f - (R.aberto ? 170.0f : 0.0f) - i * 100.0f - t * 60.0f;
    GfxRect r = { NV_TELA_W - 56 - 128, y, 128, 64 };
    ilha(r, 32.0f, al * a);
    if (m) svd_avatar((GfxRect){ r.x + 8, r.y + 8, 48, 48 }, m->av, m->nome, m->id, al * a);
    gfx_icone_cor((GfxRect){ r.x + 64, r.y + 8, 48, 48 }, ic, al * a);
  }
}

// "Esperando Sam · 18 s" (04c) ou "Alcancando · 6 s atras" (04d), no alto.
static void faixa(float a) {
  char nome[64], t[160];
  int seg = 0, total = 20;
  if (juntos_esperando(nome, sizeof nome, &seg, &total)) {
    const JtMembro *m = NULL;
    for (int i = 0; i < juntos_n_membros(); i++)
      if (juntos_membro(i) && !strcmp(juntos_membro(i)->nome, nome)) m = juntos_membro(i);
    snprintf(t, sizeof t, i18n("Esperando %s · %d s"), nome, seg);
    TxtLinha l = txt_linha(TXT_HERO_META, t, 246, 246, 250, 255);
    float w = l.w + 140.0f, h = 76, x = (NV_TELA_W - w) * .5f, y = 48;
    ilha((GfxRect){ x, y, w, h }, 38.0f, a);
    if (m) {
      GfxRect r = { x + 14, y + 12, 52, 52 };
      svd_avatar(r, m->av, m->nome, m->id, a);
      gfx_anel_fora(r, .5f, 2.5f, 3.0f, .949f, .635f, .361f, a);
    }
    gfx_icone((GfxRect){ x + 80, y + 25, 26, 26 }, "jt_ampulheta", .949f, .635f, .361f, a);
    txt_desenhar_alpha(l, x + 118, y + (h - l.h) * .5f - 4, a);
    svd_barra((GfxRect){ x + 118, y + h - 16, (float)l.w, 4 },
              total > 0 ? (int)(100.0f * (float)(total - seg) / (float)total) : 0, a);
    return;
  }
  { double atras = juntos_atraso();
    if (atras > 0.0) {
      snprintf(t, sizeof t, i18n("Alcançando · %d s atrás"), (int)(atras + .5));
      TxtLinha l = txt_linha(TXT_HERO_META, t, 246, 246, 250, 255);
      float w = l.w + 96.0f, h = 64, x = (NV_TELA_W - w) * .5f, y = 48;
      ilha((GfxRect){ x, y, w, h }, 32.0f, a);
      gfx_icone((GfxRect){ x + 26, y + 19, 26, 26 }, "jt_avancar", .45f, .68f, .98f, a);
      txt_desenhar_alpha(l, x + 66, y + (h - l.h) * .5f, a);
    } }
}

// ---------------------------------------------------------------- reagir
static const char *const REAC_K[5] = { "risada", "susto", "coracao", "palmas", "hein" };
static const char *const REAC_NOME[5] = { "Risada", "Susto", "Amei", "Palmas", "Hein?" };
#define REAC_OCIOSO_MS 10000

void juntosui_reacao_abrir(void) {
  if (juntos_n_membros() < 1) return;
  printf("[juntos] seletor de reacoes aberto\n");
  R.aberto = 1;
  R.abriuEm = R.ultimaEm = SDL_GetTicks();
}
int juntosui_reacao_aberta(void) {
  if (R.aberto && (juntos_n_membros() < 1 || SDL_GetTicks() - R.ultimaEm > REAC_OCIOSO_MS)) R.aberto = 0;
  return R.aberto;
}
int juntosui_reacao_evento(const SDL_Event *e) {
  if (!juntosui_reacao_aberta()) return 0;
  // Qualquer entrada (dedo, ponteiro, tecla) conta como "ainda escolhendo":
  // no celular so o toque existe, e o seletor fechava embaixo do dedo.
  R.ultimaEm = SDL_GetTicks();
  if (e->type == SDL_KEYUP) return 1;
  if (e->type != SDL_KEYDOWN) return 0;
  switch (e->key.keysym.sym) {
    case SDLK_LEFT: if (R.foco > 0) R.foco--; return 1;
    case SDLK_RIGHT: if (R.foco < 4) R.foco++; return 1;
    case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE:
      if (!e->key.repeat) juntos_reagir(REAC_K[R.foco]);
      R.aberto = 0;
      return 1;
    case SDLK_ESCAPE: case SDLK_BACKSPACE: case SDLK_AC_BACK: case SDLK_UP: case SDLK_DOWN:
      R.aberto = 0;
      return 1;
    default:
      // Outra tecla (play/pause do controle, numeros): fecha e segue o caminho dela.
      R.aberto = 0;
      return 0;
  }
}
// A pilula com os cinco no canto de baixo a direita, logo acima de onde as
// reacoes sobem; o nome do focado numa etiqueta em cima, a dica das teclas
// embaixo (o material e o foco sao os do player: plrui).
static void focouReacao(int i, int b) { (void)b; R.foco = i; R.ultimaEm = SDL_GetTicks(); }
static void tocouReacao(int i, int b) { (void)b; R.foco = i; juntos_reagir(REAC_K[i]); R.aberto = 0; }
static void seletor(Uint32 agora) {
  int ponteiroAtivo = ponteiro_ativo();
  float d = 76, gap = 10, pad = 14, w = 5 * d + 4 * gap + 2 * pad, h = d + 2 * pad;
  float a = (float)(agora - R.abriuEm) / 140.0f;
  if (a > 1) a = 1;
  GfxRect p = { NV_TELA_W - 56 - w, NV_TELA_H - 64 - h + (1.0f - a) * 12.0f, w, h };
  plrui_material(p, h * .5f, 1, a);
  for (int i = 0; i < 5; i++) {
    GfxRect r = { p.x + pad + i * (d + gap), p.y + pad, d, d };
    if (ponteiroAtivo) ponteiro_alvo(r.x, r.y, r.w, r.h, focouReacao, tocouReacao, i, 0);
    if (i == R.foco) plrui_pilula_foco(r, a);
    gfx_icone_cor((GfxRect){ r.x + 12, r.y + 12, 52, 52 }, iconeReacao(REAC_K[i]), a);
    if (i == R.foco) {
      TxtLinha l = txt_linha(TXT_G18M, i18n(REAC_NOME[i]), 243, 242, 239, 255);
      float pw = (float)l.w + 28.0f, ph = 36.0f, px = r.x + d * .5f - pw * .5f, py = p.y - 10.0f - ph;
      if (px + pw > NV_TELA_W - 24.0f) px = NV_TELA_W - 24.0f - pw;
      plrui_material((GfxRect){ px, py, pw, ph }, ph * .5f, 0, a);
      txt_desenhar_alpha(l, px + 14.0f, py + (ph - (float)l.h) * .5f, a);
    }
  }
  { TxtLinha l = txt_linha(TXT_G18M, i18n("◀ ▶  escolher   ·   OK  enviar   ·   Voltar  fechar"), 214, 214, 218, 255);
    float hw = (float)l.w + 28.0f, hh = 34.0f, hx = p.x + p.w - hw, hy = p.y + p.h + 10.0f;
    plrui_material((GfxRect){ hx, hy, hw, hh }, hh * .5f, 0, .85f * a);
    txt_desenhar_alpha(l, hx + 14.0f, hy + (hh - (float)l.h) * .5f, a); }
}

void juntosui_player_desenhar(Uint32 agora) {
  if (juntos_n_membros() < 1) return;
  rostos(1.0f);
  faixa(1.0f);
  reacoes(1.0f);
  if (juntosui_reacao_aberta()) seletor(agora);
}
