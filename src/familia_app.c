// Stage H Family Watching: app state (see familia.h). The main thread
// snapshots the profiles and settings; the Home catalogue worker reads through
// the registered transport (none in this build) and keeps the last cards.
#define NV_DUBLE_SESSAO
#include "familia.h"
#include "ajustes.h"
#include "perfis.h"
#include "perfilinfantil.h"
#include "descoberta.h"
#include <SDL2/SDL.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include "perfisessao.h"
#include <stdlib.h>

#define FAM_PERFIS_MAX 16
#define FAM_PASSO_MS   5000

static pthread_mutex_t trava = PTHREAD_MUTEX_INITIALIZER;
static FamPerfil perfis[FAM_PERFIS_MAX];
static int nPerfis, ativo, ativoInf, ligado;
static FamBuscar busca;
static void *buscaU;
static FamCartao cartoes[FAM_MAX];
static int nCartoes, pedido = 1;
static Uint32 lidoEm, ultimoPasso;
static int lido;   // lidoEm is meaningful (never encode it in the time itself)
static unsigned rev;
static FamAoVivo vivos[FAM_MAX];
static int nVivos;
// "Share with Family" de cada perfil SEGUNDO A CONTA (indice 1..32): 0 = nao
// sabido, 1 = nao partilha, 2 = partilha. Vale mais que o arquivo local: o local so existe para perfis ja
// abertos NESTE aparelho. Relido a cada 10 min ou quando algo muda.
#define FAM_PARTILHA_MS 600000u
static FamPartilhaConta partilhaFn;
static signed char partilhaConta[33];
static Uint32 partilhaLidaEm;
static int partilhaPedida = 1;
static volatile int partilhaRodando;
static unsigned partilhaEpoca;

void familia_definir_busca(FamBuscar fn, void *u) {
  pthread_mutex_lock(&trava);
  busca = fn; buscaU = u; pedido = 1;
  pthread_mutex_unlock(&trava);
}
void familia_definir_partilha_conta(FamPartilhaConta fn) {
  pthread_mutex_lock(&trava);
  partilhaFn = fn; partilhaPedida = 1;
  memset(partilhaConta, 0, sizeof partilhaConta);
  partilhaEpoca++;
  pthread_mutex_unlock(&trava);
}
// Fio proprio: uma RPC por perfil, fora do quadro. Resultado na tabela; se
// mudou alguem, a leitura dos cartoes e pedida de novo.
typedef struct {
  int alvos[FAM_PERFIS_MAX], n;
  FamPartilhaConta fn;
  unsigned epoca;
  NvPerfilSessao sessao;
} PartilhaPedido;
static void *fioPartilha(void *u) {
  PartilhaPedido *p = u;
  for (int i = 0; p->fn && i < p->n; i++) {
    pthread_mutex_lock(&trava);
    int atual = p->epoca == partilhaEpoca && nv_perfil_sessao_atual(p->sessao);
    pthread_mutex_unlock(&trava);
    if (!atual) break;
    int v = p->fn(p->alvos[i]);
    if (v < 0) continue;
    pthread_mutex_lock(&trava);
    if (p->epoca == partilhaEpoca && nv_perfil_sessao_atual(p->sessao) &&
        partilhaConta[p->alvos[i]] != v + 1) {
      partilhaConta[p->alvos[i]] = (signed char)(v + 1); pedido = 1;
    }
    pthread_mutex_unlock(&trava);
  }
  free(p);
  __atomic_store_n(&partilhaRodando, 0, __ATOMIC_RELEASE);
  return NULL;
}
static void lerPartilha(const FamPerfil *ps, int n) {
#ifndef NV_FAMILIA_SEM_FIO
  pthread_t f;
  PartilhaPedido *p = calloc(1, sizeof *p);
  if (!p) { partilhaPedida = 1; return; }
  pthread_mutex_lock(&trava);
  for (int i = 0; i < n && p->n < FAM_PERFIS_MAX; i++)
    if (ps[i].perfil >= 1 && ps[i].perfil <= 32 && !ps[i].temPin && !ps[i].infantil) p->alvos[p->n++] = ps[i].perfil;
  p->fn = partilhaFn; p->epoca = partilhaEpoca; p->sessao = nv_perfil_sessao_ler();
  pthread_mutex_unlock(&trava);
  if (!p->n) { free(p); return; }
  __atomic_store_n(&partilhaRodando, 1, __ATOMIC_RELEASE);
  if (pthread_create(&f, NULL, fioPartilha, p) == 0) pthread_detach(f);
  else { free(p); __atomic_store_n(&partilhaRodando, 0, __ATOMIC_RELEASE); partilhaPedida = 1; }
#else
  (void)ps; (void)n;
#endif
}
int familia_tem_busca(void) {
  int b;
  pthread_mutex_lock(&trava); b = busca != NULL; pthread_mutex_unlock(&trava);
  return b;
}

// HOME OPEN / SETTINGS CHANGE -> A FAMILY-ONLY READ. The Home catalogue cycle
// may have run before the first snapshot (row Off at that instant), so waiting
// for the next cycle could leave the row empty until a profile switch. The
// read runs on its own thread (throttled, at most one at a time); Home is
// rebuilt only when the cards actually change (familia_revisao).
static volatile int fioRodando;
static unsigned revPublicada;
static int revConhecida;
int familia_quer_ler(void) {
  int quer, eleg = 0;
  Uint32 t = SDL_GetTicks();
  pthread_mutex_lock(&trava);
  for (int i = 0; i < nPerfis; i++) eleg += familia_perfil_elegivel(&perfis[i], ativo);
  quer = busca && familia_linha_visivel(ligado, ativoInf) && eleg > 0 && !fioRodando &&
         (pedido || !lido || t - lidoEm >= FAM_REFAZ_MS);
  pthread_mutex_unlock(&trava);
  return quer;
}
static void *fioLeitura(void *u) {
  FamCartao c[FAM_MAX];
  (void)u;
  familia_atualizar(c, FAM_MAX);
  __atomic_store_n(&fioRodando, 0, __ATOMIC_RELEASE);
  return NULL;
}
static void lancarLeitura(void) {
#ifndef NV_FAMILIA_SEM_FIO
  pthread_t f;
  fioRodando = 1;
  if (pthread_create(&f, NULL, fioLeitura, NULL) == 0) pthread_detach(f);
  else fioRodando = 0;
#endif
}

void familia_passo(void) {
  FamPerfil tmp[FAM_PERFIS_MAX];
  int i, k = 0, lig, at, inf;
  Uint32 t = SDL_GetTicks();
  // PROFILE SWITCH: the cards were read for the previous viewer and may hold
  // the NEW viewer's own activity. Drop them now and re-snapshot at once;
  // never wait for the throttle.
  { int atNow = perfis_ativo(), trocou;
    pthread_mutex_lock(&trava);
    trocou = ativo != atNow;
    if (trocou) {
      if (nCartoes) rev++;
      nCartoes = 0; nPerfis = 0; nVivos = 0; ativo = atNow; lido = 0; pedido = 1; ultimoPasso = 0;
      partilhaPedida = 1; partilhaLidaEm = 0; partilhaEpoca++;
      memset(partilhaConta, 0, sizeof partilhaConta);
    }
    pthread_mutex_unlock(&trava);
    if (trocou) printf("[familia] profile changed: cards cleared\n"); }
  { unsigned r = familia_revisao();
    if (!revConhecida) { revPublicada = r; revConhecida = 1; }
    else if (r != revPublicada && !fioRodando) {
      revPublicada = r;
      printf("[familia] cards changed: rebuilding Home\n");
      desc_repetir();
    } }
  if (ultimoPasso && t - ultimoPasso < FAM_PASSO_MS) return;
  ultimoPasso = t | 1;
  lig = ajustes_familia();
  at = perfis_ativo();
  inf = perfil_infantil_ativo();
  // Row off or child viewer: no per-profile reads of anything at all.
  if (familia_linha_visivel(lig, inf)) {
    for (i = 0; i < perfis_n() && k < FAM_PERFIS_MAX; i++) {
      const ContaPerfil *c = perfis_item(i);
      FamPerfil *p = &tmp[k];
      if (!c || c->indice <= 0 || c->indice == at) continue;
      memset(p, 0, sizeof *p);
      p->perfil = c->indice;
      snprintf(p->nome, sizeof p->nome, "%s", c->nome);
      snprintf(p->avatar, sizeof p->avatar, "%s", c->avatarUrl);
      snprintf(p->cor, sizeof p->cor, "%s", c->corHex);
      p->temPin = c->temPin;
      p->infantil = perfil_infantil(c->indice);
      // A conta decide quando sabe (o perfil sincroniza o proprio ajuste).
      // Only read the local fallback when the account has no answer. Known
      // consent must not keep parsing every profile's settings on the UI thread.
      int v = 0;
      if (c->indice >= 1 && c->indice <= 32) {
        pthread_mutex_lock(&trava); v = partilhaConta[c->indice]; pthread_mutex_unlock(&trava);
      }
      p->partilha = v > 0 ? v - 1 : ajustes_familia_partilha_perfil(c->indice);
      k++;
    }
  }
  pthread_mutex_lock(&trava);
  memcpy(perfis, tmp, sizeof *tmp * (size_t)k);
  nPerfis = k; ativo = at; ativoInf = inf; ligado = lig;
  pthread_mutex_unlock(&trava);
  { static int ultimo = -1;
    int eleg = 0;
    for (i = 0; i < k; i++) eleg += familia_perfil_elegivel(&tmp[i], at);
    int estado = (lig ? 1 : 0) | (inf ? 2 : 0) | (eleg << 2);
    if (estado != ultimo) {
      // Eligibility changed (sharing off, PIN, child...): drop stale cards now.
      if (ultimo >= 0) { pthread_mutex_lock(&trava); if (nCartoes) rev++; pedido = 1; pthread_mutex_unlock(&trava); }
      ultimo = estado;
      printf("[familia] row %s, viewer child %d, %d other profile(s), %d sharing/eligible\n",
             lig ? "on" : "off", inf, k, eleg);
    } }
  // A partilha dos outros perfis, da conta: ao ligar a fileira, a cada 10 min
  // e depois de uma troca de perfil ou ajuste (partilhaPedida).
  if (familia_linha_visivel(lig, inf) && k && partilhaFn && !__atomic_load_n(&partilhaRodando, __ATOMIC_ACQUIRE) &&
      (partilhaPedida || !partilhaLidaEm || t - partilhaLidaEm >= FAM_PARTILHA_MS)) {
    partilhaPedida = 0; partilhaLidaEm = t | 1;
    lerPartilha(tmp, k);
  }
  if (familia_quer_ler()) lancarLeitura();
}

// A card stays only while its profile is still eligible NOW (it may have been
// PIN-locked, marked child or stopped sharing since the read).
static int aindaElegivel(int perfil) {
  // Never the viewer's own card, whatever the snapshot says.
  if (perfil == perfis_ativo() || ativo != perfis_ativo()) return 0;
  for (int i = 0; i < nPerfis; i++)
    if (perfis[i].perfil == perfil) return familia_perfil_elegivel(&perfis[i], ativo);
  return 0;
}

int familia_atualizar(FamCartao *out, int max) {
  FamPerfil snap[FAM_PERFIS_MAX];
  int n, k = 0, lig, at, inf, ler;
  FamBuscar b;
  void *u;
  Uint32 t = SDL_GetTicks();
  NvPerfilSessao sessao = nv_perfil_sessao_ler();
  unsigned epoca;
  pthread_mutex_lock(&trava);
  epoca = partilhaEpoca;
  memcpy(snap, perfis, sizeof *perfis * (size_t)nPerfis); n = nPerfis;
  lig = ligado; at = ativo; inf = ativoInf; b = busca; u = buscaU;
  ler = pedido || !lido || t - lidoEm >= FAM_REFAZ_MS;
  pthread_mutex_unlock(&trava);
  if (!familia_linha_visivel(lig, inf) || !b) {
    pthread_mutex_lock(&trava);
    if (nCartoes) { nCartoes = 0; rev++; }
    pedido = 0;
    pthread_mutex_unlock(&trava);
    return 0;
  }
  if (ler) {
    FamCartao novo[FAM_MAX];
    int nn = familia_montar(snap, n, at, inf, lig, b, u, novo, FAM_MAX);
    pthread_mutex_lock(&trava);
    if (epoca != partilhaEpoca || !nv_perfil_sessao_atual(sessao)) {
      pthread_mutex_unlock(&trava); return 0;
    }
    if (nn != nCartoes || memcmp(novo, cartoes, sizeof *novo * (size_t)nn)) rev++;
    memcpy(cartoes, novo, sizeof *novo * (size_t)nn); nCartoes = nn;
    lidoEm = t; lido = 1; pedido = 0;
    pthread_mutex_unlock(&trava);
    printf("[familia] %d card(s)\n", nn);
  }
  pthread_mutex_lock(&trava);
  for (int i = 0; i < nCartoes && k < max; i++)
    if (aindaElegivel(cartoes[i].perfil)) out[k++] = cartoes[i];
  pthread_mutex_unlock(&trava);
  return k;
}

// WATCH TOGETHER: um perfil com sala viva vira "Watching now" no cartao dele,
// com o titulo/episodio da sala. Sem cartao ainda (a leitura e de 2 em 2 min),
// nasce um do retrato do perfil — so se ele e elegivel (partilha, sem PIN...).
static void aplicarVivo(FamCartao *c, const FamAoVivo *v) {
  char id[64];
  int t = 0, e = 0;
  const char *dp = strchr(v->ep, ':');
  snprintf(id, sizeof id, "%.*s", dp ? (int)(dp - v->ep) : (int)strlen(v->ep), v->ep);
  if (dp) sscanf(dp, ":%d:%d", &t, &e);
  if (strcmp(c->id, id) || c->temporada != t || c->episodio != e) {
    c->pct = 0; c->restanteMin = -1;
  }
  snprintf(c->id, sizeof c->id, "%s", id);
  snprintf(c->tipo, sizeof c->tipo, "%s", dp ? "series" : "movie");
  c->temporada = t; c->episodio = e;
  c->estado = FAM_EM_CURSO;
  c->aoVivo = 1;
  snprintf(c->sala, sizeof c->sala, "%s", v->sala);
}
static const FamAoVivo *vivoDe(int perfil) {
  for (int i = 0; i < nVivos; i++) if (vivos[i].perfil == perfil) return &vivos[i];
  return NULL;
}
static int cartaoNovoVivo(const FamAoVivo *v, FamCartao *c) {
  for (int i = 0; i < nPerfis; i++)
    if (perfis[i].perfil == v->perfil && aindaElegivel(v->perfil)) {
      memset(c, 0, sizeof *c);
      c->perfil = v->perfil;
      snprintf(c->nome, sizeof c->nome, "%s", perfis[i].nome);
      snprintf(c->avatar, sizeof c->avatar, "%s", perfis[i].avatar);
      snprintf(c->cor, sizeof c->cor, "%s", perfis[i].cor);
      aplicarVivo(c, v);
      return 1;
    }
  return 0;
}

void familia_definir_ao_vivo(const FamAoVivo *v, int n) {
  if (n < 0) n = 0;
  if (n > FAM_MAX) n = FAM_MAX;
  pthread_mutex_lock(&trava);
  if (n != nVivos || (n && memcmp(vivos, v, sizeof *v * (size_t)n))) {
    if (n) memcpy(vivos, v, sizeof *v * (size_t)n);
    nVivos = n;
    rev++;
  }
  pthread_mutex_unlock(&trava);
}

// Cache only, never a read: what the Home catalogue cycle uses. Reads happen
// on the Family thread alone (familia_passo), so a settings change or a Home
// open costs one read per eligible profile, not one per caller.
int familia_cartoes(FamCartao *out, int max) {
  int k = 0;
  pthread_mutex_lock(&trava);
  if (familia_linha_visivel(ligado, ativoInf)) {
    // Quem esta ao vivo vem primeiro: e o cartao que tem o que fazer (Join).
    for (int j = 0; j < nVivos && k < max; j++) {
      int achou = 0;
      for (int i = 0; i < nCartoes; i++)
        if (cartoes[i].perfil == vivos[j].perfil && aindaElegivel(cartoes[i].perfil)) {
          out[k] = cartoes[i]; aplicarVivo(&out[k], &vivos[j]); k++; achou = 1; break;
        }
      if (!achou && cartaoNovoVivo(&vivos[j], &out[k])) k++;
    }
    for (int i = 0; i < nCartoes && k < max; i++)
      if (aindaElegivel(cartoes[i].perfil) && !vivoDe(cartoes[i].perfil)) out[k++] = cartoes[i];
  }
  pthread_mutex_unlock(&trava);
  return k;
}

int familia_cartao_do_perfil(int perfil, FamCartao *out) {
  int ok = 0;
  pthread_mutex_lock(&trava);
  for (int i = 0; i < nCartoes; i++)
    if (cartoes[i].perfil == perfil && aindaElegivel(perfil)) {
      if (out) { *out = cartoes[i]; if (vivoDe(perfil)) aplicarVivo(out, vivoDe(perfil)); }
      ok = 1; break;
    }
  if (!ok && vivoDe(perfil)) {
    FamCartao c;
    if (cartaoNovoVivo(vivoDe(perfil), &c)) { if (out) *out = c; ok = 1; }
  }
  pthread_mutex_unlock(&trava);
  return ok;
}

// Home opened: snapshot now; a read follows only if the cards are stale (2 min).
void familia_home_aberta(void) {
  pthread_mutex_lock(&trava);
  ultimoPasso = 0;
  pthread_mutex_unlock(&trava);
}

void familia_ajuste_mudou(void) {
  pthread_mutex_lock(&trava);
  partilhaPedida = 1;
  pedido = 1; ultimoPasso = 0;
  pthread_mutex_unlock(&trava);
  familia_passo();
  desc_repetir();
}

void familia_esquecer(void) {
  pthread_mutex_lock(&trava);
  memset(partilhaConta, 0, sizeof partilhaConta);
  partilhaEpoca++; partilhaPedida = 1; partilhaLidaEm = 0;
  nPerfis = 0; nCartoes = 0; nVivos = 0; lidoEm = 0; lido = 0; pedido = 1; ultimoPasso = 0; rev++;
  pthread_mutex_unlock(&trava);
}

unsigned familia_revisao(void) {
  unsigned r;
  pthread_mutex_lock(&trava); r = rev; pthread_mutex_unlock(&trava);
  return r;
}
