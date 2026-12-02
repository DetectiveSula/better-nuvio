// Item aberto pelo id do TMDB ("tmdb:1400336", lista da conta): a busca de
// fontes pergunta tambem pelo IMDb dele. O AIOStreams responde 0 fontes ao id
// do TMDB e 18 ao IMDb (BlueStacks, 29/11/2026). Rede falsa, addons.c real.
#include <assert.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <stdio.h>
// A entrega real tem o harness watchstate_poda.sh; aqui nao ha diario.
void wsenvio_podar(void) {}
void wsenvio_podar_addon(const char *base) { (void)base; }
#include <string.h>
#include <unistd.h>
#include "stub_perfisessao.h"
#include "../src/fontecache.c"

// Regional provider discovery has its own harness; keep this cache fixture
// limited to its mocked addon transport.
void ondever_pedir(const char *id, int series, long tmdb) {
  (void)id; (void)series; (void)tmdb;
}

int dados_gravar_leve(const char *nome, const char *conteudo) { (void)nome; (void)conteudo; return 1; }

static _Atomic Uint32 relogio = 100000;
static _Atomic int pedidos;
static const char *conta = "conta-a";
static int perfil = 1, fontesRede = 2, trocaNaRede;
static int nLista;
static Uint32 idadeLista;
static char pedidoAlvo[64], listaAlvo[64];
static Stream *listaAtiva;

Uint32 SDL_GetTicks(void) { return atomic_load(&relogio); }
const char *sessao_usuario(void) { return conta; }
int perfis_ativo(void) { return perfil; }
int player_carregando(void) { return 0; }
void debrid_nova_busca(void) { }
void debrid_definir_episodio(int t, int e) { (void)t; (void)e; }
int debrid_resolver_cache(const char *hash, int indice, char *url, unsigned tam, int *fora) {
  *fora = 0;
  (void)hash; (void)indice; (void)url; (void)tam;
  assert(!"cache VOD nao pode resolver debrid"); return 0;
}
const char *i18n(const char *s) { return s; }
void marco(const char *s) { (void)s; }
const char *rede_url_publica(const char *url, char *d, unsigned tam) {
  snprintf(d, tam, "%s", url); return d;
}
const char *rede_ultimo_erro(void) { return ""; }
char *rede_baixar(const char *url, int timeout);
char *rede_baixar_st(const char *url, int seconds, const char *const *headers, int *status) {
  (void)headers; char *body = rede_baixar(url, seconds);
  if (status) *status = body ? 200 : 0; return body;
}
static int pedidosTmdb, pedidosStreamTmdb, pedidosStreamTt, tmdbFalha;
static char ultimoTt[64];
char *rede_baixar(const char *url, int timeout) {
  (void)timeout;
  if (strstr(url, "manifest.json"))
    return strdup("{\"id\":\"fx\",\"resources\":[\"stream\"],\"types\":[\"movie\",\"series\"]}");
  if (strstr(url, "api.themoviedb.org/3/")) {
    pedidosTmdb++;
    assert(strstr(url, "/external_ids?api_key=chave-teste"));
    if (tmdbFalha) return NULL;
    if (strstr(url, "/movie/1400336/")) return strdup("{\"id\":1400336,\"imdb_id\":\"tt34966140\"}");
    if (strstr(url, "/tv/555/")) return strdup("{\"nested\":{\"imdb_id\":\"tt9999999\"},\"id\":555,\"imdb_id\":\"tt0000555\"}");
    return strdup("{\"id\":9,\"imdb_id\":null}");
  }
  assert(strstr(url, "/stream/") && strstr(url, ".json"));
  atomic_fetch_add(&pedidos, 1);
  if (strstr(url, "tmdb")) { pedidosStreamTmdb++; return strdup("{\"streams\":[]}"); }
  if (strstr(url, "/tt")) {
    const char *t = strstr(url, "/tt"); pedidosStreamTt++;
    snprintf(ultimoTt, sizeof ultimoTt, "%.*s", (int)(strstr(t, ".json") - t - 1), t + 1);
    return strdup("{\"streams\":[{\"url\":\"https://video.invalid/a.mp4\"}]}");
  }
  return strdup("{\"streams\":[]}");
}
const char *desc_chave_tmdb_reserva(void) { return "chave-teste"; }
int stream_extrair(const char *json, const char *provedor, Stream **saida) {
  (void)provedor;
  *saida = NULL;
  if (!strstr(json, "video.invalid")) return 0;
  *saida = calloc((size_t)fontesRede, sizeof(Stream));
  assert(*saida);
  for (int i = 0; i < fontesRede; i++)
    snprintf((*saida)[i].url, sizeof (*saida)[i].url, "https://video.invalid/%d", i);
  return fontesRede;
}
void stream_definir_alvo(const char *id) { snprintf(pedidoAlvo, sizeof pedidoAlvo, "%s", id); }
void stream_folha_canal(int sim) { (void)sim; }
void stream_filtro_tipo(const char *tipo) { (void)tipo; }
// F11: Jellyfin targets are routed away from addons; not exercised here.
#include "jellyfin.h"
int servidores_fontes_pedir(const char *alvo) { (void)alvo; return 0; }
int servidores_fontes_colher(const char *alvo, Stream **l, int *n) {
  (void)alvo; if (l) *l = NULL; if (n) *n = 0; return JF_FONTES_FALHOU; }
uint64_t badges_detectar(const char *m) { (void)m; return 0; }
void stream_definir_lista_idade(const Stream *l, int n, Uint32 idade) {
  free(listaAtiva);
  listaAtiva = n > 0 ? malloc(sizeof(Stream) * (size_t)n) : NULL;
  if (listaAtiva) memcpy(listaAtiva, l, sizeof(Stream) * (size_t)n);
  nLista = n;
  idadeLista = idade;
  snprintf(listaAlvo, sizeof listaAlvo, "%s", pedidoAlvo);
}
void stream_preparar_dica_p2p(const Stream *l, int n) { (void)l; (void)n; }
void stream_definir_lista(const Stream *l, int n) { stream_definir_lista_idade(l, n, 0); }
// #221: a busca real publica por addon; a lista cresce sem ser trocada.
void stream_lista_acrescentar(const Stream *l, int n, int o) {
  Stream *t;
  (void)o;
  if (n <= 0) return;
  t = realloc(listaAtiva, sizeof(Stream) * (size_t)(nLista + n));
  assert(t);
  listaAtiva = t;
  memcpy(listaAtiva + nLista, l, sizeof(Stream) * (size_t)n);
  if (!nLista) { idadeLista = 0; snprintf(listaAlvo, sizeof listaAlvo, "%s", pedidoAlvo); }
  nLista += n;
}
void stream_invalidar(const char *p) { (void)p; stream_definir_lista(NULL, 0); listaAlvo[0] = 0; }
int stream_n(void) { return nLista; }
int stream_lista_do_alvo(const char *id) { return nLista > 0 && !strcmp(listaAlvo, id); }

static void buscarTituloModo(const char *id, const char *tipo, int renovar) {
  int limite;
  stream_definir_alvo(id);
  if (renovar) addons_buscar_renovar(id, tipo);
  else addons_buscar(id, tipo);
  for (limite = 0; limite < 4000 && addons_estado() == ADD_BUSCANDO; limite++) usleep(1000);
  assert(limite < 4000);
}
static void buscarTitulo(const char *id, const char *tipo) { buscarTituloModo(id, tipo, 0); }
static FontecacheEscopo escopo(void) {
  FontecacheEscopo e = {0};
  snprintf(e.conta, sizeof e.conta, "%s", conta);
  e.perfil = perfil; e.addons = addons_versao(); e.geracao = fontecache_vod_geracao();
  return e;
}
static size_t bytesCache(void) {
  size_t bytes = 0;
  pthread_mutex_lock(&trava);
  for (int i = 0; i < FONTECACHE_VOD_MAX; i++)
    bytes += (size_t)vod[i].resposta.n * sizeof(Stream);
  pthread_mutex_unlock(&trava);
  return bytes;
}
static void listaAddon(void) {
  AddonRemoto a = {0};
  strcpy(a.url, "https://addon.invalid/manifest.json");
  strcpy(a.nome, "Fixture"); a.ativo = 1;
  addons_definir_lista(&a, 1);
}
int main(void) {
  listaAddon();
  // Filme aberto pelo TMDB: 0 fontes pelo id do item, as do IMDb entram.
  buscarTitulo("tmdb:1400336", "movie");
  assert(pedidosTmdb == 1 && pedidosStreamTmdb == 1 && pedidosStreamTt == 1);
  assert(!strcmp(ultimoTt, "tt34966140") && nLista == 2 && addons_estado() == ADD_PRONTO);
  puts("tmdb:1400336 -> 0 fontes pelo TMDB, 2 pelo IMDb tt34966140: lista com 2");
  // A traducao fica na memoria: a segunda busca do mesmo titulo nao volta ao TMDB.
  fontecache_vod_limpar();
  buscarTitulo("tmdb:1400336", "movie");
  assert(pedidosTmdb == 1 && nLista == 2);
  puts("mesmo titulo de novo: sem novo pedido ao TMDB");
  // Serie: o episodio segue no IMDb ("tt0000555:1:3").
  buscarTitulo("tmdb:555:1:3", "series");
  assert(pedidosTmdb == 2 && !strcmp(ultimoTt, "tt0000555:1:3") && nLista == 2);
  puts("tmdb:555:1:3 -> tt0000555:1:3");
  // TMDB sem IMDb para o titulo, ou fora do ar: a busca segue so pelo id do item.
  { int antesTt = pedidosStreamTt;
    buscarTitulo("tmdb:9", "movie");
    assert(pedidosStreamTt == antesTt && nLista == 0 && addons_estado() == ADD_VAZIO);
    tmdbFalha = 1;
    buscarTitulo("tmdb:777", "movie");
    assert(pedidosStreamTt == antesTt && nLista == 0);
    tmdbFalha = 0; }
  puts("sem IMDb no TMDB, ou TMDB fora do ar: so o id do item, sem inventar");
  // Item que ja e IMDb: nenhum pedido ao TMDB.
  { int antes = pedidosTmdb;
    buscarTitulo("tt1234567", "movie");
    assert(pedidosTmdb == antes && nLista == 2); }
  puts("item tt: o TMDB nem e consultado");
  addons_encerrar();
  puts("addons tmdb->imdb: PASS");
  return 0;
}
void sync_sujar_addons(const char *url) { (void)url; }
#include "watchstate.h"
void ws_decl_ler(const char *corpo, WsDecl *d) { (void)corpo; if (d) memset(d, 0, sizeof *d); }
