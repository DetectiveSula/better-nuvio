// Actual addon workers, parser, VOD cache, catalogue and persisted progress.
// Only the provider transport and platform services are fixtures.
#define main previous_tmdb_fixture_main
#define stream_extrair fixture_stream_extrair
#define badges_detectar fixture_badges_detectar
#define rede_baixar fixture_rede_baixar
#define rede_baixar_st fixture_rede_baixar_st
#include "addons_tmdb_imdb.c"
#undef main
#undef stream_extrair
#undef badges_detectar
#undef rede_baixar
#undef rede_baixar_st
#include "catalogo.h"
#include "progresso.h"
#include "debrid.h"
#include "plugins.h"
void plugins_resumo(const char *id, const char *type, PlugResumo *out) {
  (void)id; (void)type; memset(out, 0, sizeof *out);
}

static const char *response;
static char wire[2048];
char *rede_baixar(const char *url, int seconds) {
  (void)seconds;
  if (strstr(url, "manifest.json"))
    return strdup("{\"id\":\"fixture\",\"resources\":[\"stream\"],\"types\":[\"movie\",\"series\"]}");
  if (strstr(url, "api.themoviedb.org")) {
    assert(strstr(url, "/tv/101/external_ids?"));
    return strdup("{\"id\":101,\"imdb_id\":\"tt1000001\"}");
  }
  assert(strstr(url, "/stream/series/") && !strstr(url, "Namesake"));
  assert(strlen(wire) + strlen(url) + 2 < sizeof wire);
  strcat(wire, url); strcat(wire, "\n");
  // The primary TMDB namespace has no streams; the verified IMDb alias does.
  return strdup(strstr(url, "/tmdb:") ? "{\"streams\":[]}" : response);
}
char *rede_baixar_st(const char *url, int seconds, const char *const *headers, int *status) {
  (void)headers; *status = 200; return rede_baixar(url, seconds);
}
void debrid_contexto_capturar(DebridContexto *c) { memset(c, 0, sizeof *c); }
void debrid_contexto_entrar(const DebridContexto *c) { (void)c; }
void debrid_contexto_sair(void) {}

static struct { char name[64]; char *body; } files[8];
static int writes;
static char **fileSlot(const char *name) {
  for (int i = 0; i < 8; i++) {
    if (!files[i].name[0]) snprintf(files[i].name, sizeof files[i].name, "%s", name);
    if (!strcmp(files[i].name, name)) return &files[i].body;
  }
  assert(!"unexpected file"); return NULL;
}
char *dados_ler(const char *name) { char *s = *fileSlot(name); return s ? strdup(s) : NULL; }
int dados_gravar(const char *name, const char *body) {
  char **s = fileSlot(name); free(*s); *s = strdup(body); writes++; return *s != NULL;
}
int dados_apagar(const char *name) { char **s = fileSlot(name); free(*s); *s = NULL; return 1; }
const char *dados_dir(void) { return ""; }
int ajustes_idioma(void) { return 0; }
const char *desc_genero_pt(const char *s) { return s; }

static void checkState(const CatItem before[2], int previousWrites) {
  ProgRegistro p;
  for (int i = 0; i < 2; i++) {
    CatItem c; assert(cat_copiar_item(i, &c));
    assert(!strcmp(c.imdb, before[i].imdb));
    assert(!strcmp(c.titulo, before[i].titulo) && !strcmp(c.meta, before[i].meta));
    assert(c.temporada == before[i].temporada && c.episodio == before[i].episodio);
    assert(c.progresso == before[i].progresso);
  }
  assert(writes == previousWrites);
  assert(prog_por_chave("tt1000001_s2e3", &p) && p.posSeg == 10);
  assert(prog_por_chave("tt10000010_s2e3", &p) && p.posSeg == 20);
}

int main(int argc, char **argv) {
  assert(argc == 2);
  const char *mode = argv[1]; int expected = 0;
  response = "{\"meta\":{\"id\":\"tt10000010\",\"name\":\"Namesake\",\"releaseInfo\":\"2013\"},"
    "\"streams\":[{\"url\":\"https://video.invalid/wrong.mp4\"}]}";
  if (!strcmp(mode, "per-stream")) {
    response = "{\"streams\":[{\"imdbId\":\"tt10000010\",\"name\":\"Namesake\",\"url\":\"https://video.invalid/wrong.mp4\"},"
      "{\"imdbId\":\"tt1000001\",\"season\":2,\"episode\":3,\"url\":\"https://video.invalid/right.mp4\"}]}";
    expected = 1;
  } else if (!strcmp(mode, "missing")) {
    response = "{\"meta\":{\"name\":\"Namesake\",\"releaseInfo\":\"2013\"},\"streams\":[{"
      "\"id\":\"opaque-source-key\",\"url\":\"https://video.invalid/right.mp4\",\"name\":\"Namesake\"}]}";
    expected = 1;
  } else if (!strcmp(mode, "episode")) {
    response = "{\"streams\":[{\"imdbId\":\"tt1000001\",\"season\":1,\"episode\":3,\"url\":\"https://video.invalid/wrong.mp4\"}]}";
  } else if (!strcmp(mode, "mapped") || !strcmp(mode, "cache-switch")) {
    response = "{\"meta\":{\"id\":\"tt1000001\",\"name\":\"Namesake\"},\"streams\":[{\"url\":\"https://video.invalid/right.mp4\"}]}";
    expected = 1;
  } else assert(!strcmp(mode, "envelope") || !strcmp(mode, "mapped-wrong"));

  assert(prog_gravar_local("tt1000001", 2, 3, 10, 600, 1));
  assert(prog_gravar_local("tt10000010", 2, 3, 20, 600, 1));
  CatItem titles[2] = {{0}}, before[2];
  for (int i = 0; i < 2; i++) {
    snprintf(titles[i].imdb, sizeof titles[i].imdb, "%s", i ? "tt10000010" : "tt1000001");
    strcpy(titles[i].tipo, "series"); strcpy(titles[i].titulo, "Namesake");
    strcpy(titles[i].meta, i ? "2013" : "2003");
    titles[i].temporada = 2; titles[i].episodio = 3;
  }
  cat_definir_tudo(titles, 2, NULL, 0);
  for (int i = 0; i < 2; i++) assert(cat_copiar_item(i, &before[i]));
  const int previousWrites = writes;
  listaAddon();
  const char *target = !strncmp(mode, "mapped", 6) ? "tmdb:101:2:3" : "tt1000001:2:3";
  stream_definir_alvo(target);
  buscarTitulo(target, "series");
  assert(nLista == expected);
  if (!expected) {
    char reason[256];
    assert(addons_motivo_vazio(reason, sizeof reason));
    assert(strstr(reason, "selected title or episode"));
  }
  if (expected) assert(strstr(listaAtiva[0].url, "/right.mp4"));
  if (expected) assert(!strcmp(listaAlvo, target));
  checkState(before, previousWrites);
  if (!strcmp(mode, "cache-switch")) {
    // A cached namesake response must not be used for the other show. Its
    // explicit wrong ID must also be rejected if the provider repeats it.
    stream_definir_alvo("tt10000010:2:3");
    buscarTitulo("tt10000010:2:3", "series");
    assert(nLista == 0);
    checkState(before, previousWrites);
    size_t requestsBefore = strlen(wire);
    stream_definir_alvo(target); buscarTitulo(target, "series");
    assert(nLista == 1 && !strcmp(listaAlvo, target));
    assert(strlen(wire) == requestsBefore); // original cache still belongs to A
    checkState(before, previousWrites);
  }
  assert(strstr(wire, "/tt1000001:2:3.json"));
  // Next episode preload and same-addon renewal use the captured worker.
  AddonsConsulta *snapshot = addons_consulta_capturar(); assert(snapshot);
  Stream *out = NULL;
  int n = addons_consulta_consultar(snapshot, target, "series", 1, NULL, NULL, &out);
  assert(n == expected);
  if (expected) assert(out && strstr(out[0].url, "/right.mp4"));
  free(out); addons_consulta_liberar(snapshot);
  checkState(before, previousWrites);
  free(listaAtiva); listaAtiva = NULL; fontecache_vod_limpar();
  for (int i = 0; i < 8; i++) free(files[i].body);
  printf("PASS AIO request ownership, provider response and history: %s\n", mode);
}
