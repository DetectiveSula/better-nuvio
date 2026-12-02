// Production metadata transport/cache/detail regression. All IDs are synthetic;
// the title is deliberately identical and never supplies identity evidence.
#define main original_metadata_fixture_main
#include "detalheanime.c"
#undef main

static const char *correct =
  "{\"meta\":{\"id\":\"tt1000001\",\"type\":\"series\",\"name\":\"Namesake\","
  "\"releaseInfo\":\"2003\",\"poster\":\"https://fixture.invalid/old.jpg\","
  "\"description\":\"Original series\",\"videos\":[{\"id\":\"tt1000001:2:3\","
  "\"season\":2,\"episode\":3,\"name\":\"Original episode\"}]}}";
static const char *wrong =
  "{\"meta\":{\"id\":\"tt10000010\",\"type\":\"series\",\"name\":\"Namesake\","
  "\"releaseInfo\":\"2013\",\"poster\":\"https://fixture.invalid/new.jpg\","
  "\"description\":\"Different series\",\"videos\":[{\"id\":\"tt10000010:2:3\","
  "\"season\":2,\"episode\":3,\"name\":\"Wrong episode\"}]}}";

int main(int argc, char **argv) {
  assert(argc == 2);
  fakePerfil = fakePerfilSessao = 1;
  nRotas = nPedidos = 0; nFake = 0; addonMeta = 1;
  fakeMetaExterno = fakeTmdbBasico = fakeTmdbArte = 0;
  fakeIdioma = "en-US";
  limparCacheMeta();
  if (!strcmp(argv[1], "catalogue")) {
    CatItem item;
    const char *json = "{\"_provider\":{\"name\":\"Other\",\"moviedb_id\":102},"
      "\"id\":\"tmdb:101\",\"name\":\"Namesake\",\"type\":\"series\","
      "\"poster\":\"https://fixture.invalid/a.jpg\"}";
    assert(deMeta(json, NULL, "series", &item));
    assert(!strcmp(item.titulo, "Namesake"));
    assert(item.tmdb == 101);
  } else if (!strcmp(argv[1], "provider")) {
    rota("catalog.nuvio.tv", wrong);
    rota("v3-cinemeta", correct);
    char *c = metaprov_meta("series", "tt1000001", 10, NULL);
    assert(c && strstr(c, "Original series"));
    free(c);
  } else if (!strcmp(argv[1], "addon")) {
    rota("addon.test", wrong);
    char *c = metaDoAddonT(0, "series", "tt1000001", 8);
    assert(!c);
  } else if (!strcmp(argv[1], "cached-addon")) {
    char key[96];
    snprintf(key, sizeof key, "%08x/series/tt1000001", hashBaseAddon(addons_base(0)));
    metaCacheGuardar(key, wrong);
    rota("addon.test", correct);
    char *c = metaDoAddonT(0, "series", "tt1000001", 8);
    assert(c && strstr(c, "Original series"));
    free(c);
  } else if (!strcmp(argv[1], "detail")) {
    nFake = 1;
    fake[0] = (FakeAddon){"Metadata", "https://addon.test/SEGREDO", "org.namesake", "tt", 0};
    rota("addon.test", wrong);
    rota("catalog.nuvio.tv", correct);
    catalogoDe("tt1000001", "series", "Namesake", "org.namesake");
    abrir();
    assert(!strcmp(cat_item(0)->imdb, "tt1000001"));
    assert(!strcmp(cat_item(0)->sinopse, "Original series"));
    assert(cat_n_episodios(0) == 1);
    const CatEp *e = cat_episodio(0, 0);
    assert(e && !strcmp(e->nome, "Original episode"));
    char id[96];
    assert(cat_id_stream(0, 2, 3, id, sizeof id));
    assert(!strcmp(id, "tt1000001:2:3"));
  } else if (!strcmp(argv[1], "cached-catalog")) {
    char key[96];
    desc_meta_chave(key, sizeof key, "series", "tt1000001");
    metaCacheGuardar(key, wrong);
    rota("catalog.nuvio.tv", correct);
    int film = 0;
    char *c = cinemetaMeta("series", "tt1000001", &film);
    assert(c && strstr(c, "Original series"));
    free(c);
  } else assert(!"unknown scenario");
  limparCacheMeta();
  printf("PASS namesake metadata %s\n", argv[1]);
}
