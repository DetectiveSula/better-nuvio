#define main catalog_identity_fixture_main
#include "catalog_episode_identity512.c"
#undef main

// No watch history in this fixture; catalogue publication can still query it.
void prog_chave(char *dst, unsigned n, const char *id, int t, int e) {
  snprintf(dst, n, "%s_s%de%d", id, t, e);
}
int prog_por_chave(const char *id, ProgRegistro *out) { (void)id; (void)out; return 0; }
int prog_oculto_vence(const char *id, long long ms) { (void)id; (void)ms; return 0; }

#ifndef NV_CW_IDENTITY_MAIN
#define NV_CW_IDENTITY_MAIN main
#endif
int NV_CW_IDENTITY_MAIN(void) {
  const char *ids[] = {"tt21975436", "kitsu:7442", "tmdb:123"};
  const char *videos[] = {"tt21975436:2:5", "kitsu:7442:17", "provider:opaque-video"};
  for (int i = 0; i < 3; i++) {
    CatItem copies[2] = {title(0), title(0)};
    for (int k = 0; k < 2; k++) {
      strcpy(copies[k].imdb, ids[i]);
      strcpy(copies[k].origem, "configured-addon");
    }
    CatEp episode = ep(2, 5, 0);
    strcpy(episode.vid, videos[i]);
    cat_definir_tudo(copies, 2, NULL, 0);
    cat_definir_episodios(1, &episode, 1);
    char detail[96], cw[96], next[96];
    assert(cat_id_stream(1, 2, 5, detail, sizeof detail));
    assert(cat_id_stream(0, 2, 5, cw, sizeof cw));
    assert(cat_id_stream(cat_indice_titulo(ids[i], 0), 2, 5, next, sizeof next));
    assert(!strcmp(detail, videos[i]));
    assert(!strcmp(cw, detail) && !strcmp(next, detail));
    assert(!strcmp(copies[0].tipo, copies[1].tipo));
    assert(!strcmp(copies[0].origem, copies[1].origem));
  }
  // Two namesake shows remain distinct even if an addon supplies the other
  // show's compound video ID. Detail, CW and Next use the selected parent.
  {
    CatItem copies[3] = {title(0), title(0), title(0)};
    const char *ids[] = {"tt1000001", "tt1000001:2:5", "tt10000010"};
    for (int k = 0; k < 3; k++) {
      strcpy(copies[k].titulo, "Namesake Show");
      strcpy(copies[k].imdb, ids[k]);
    }
    CatEp episode = ep(2, 5, 0);
    strcpy(episode.vid, "tt10000010:2:5");
    cat_definir_tudo(copies, 3, NULL, 0);
    cat_definir_episodios(0, &episode, 1);
    cat_definir_episodios(2, &episode, 1);
    char id[96];
    for (int k = 0; k < 2; k++) {
      assert(cat_id_stream(k, 2, 5, id, sizeof id));
      assert(!strcmp(id, "tt1000001:2:5"));
    }
    assert(cat_id_stream(2, 2, 5, id, sizeof id));
    assert(!strcmp(id, "tt10000010:2:5"));
    // Valid remapping within the selected show keeps the published numbering.
    strcpy(episode.vid, "tt1000001:1:17");
    cat_definir_episodios(0, &episode, 1);
    assert(cat_id_stream(0, 2, 5, id, sizeof id));
    assert(!strcmp(id, episode.vid));
    strcpy(episode.vid, "addon:opaque-video");
    cat_definir_episodios(0, &episode, 1);
    assert(cat_id_stream(0, 2, 5, id, sizeof id));
    assert(!strcmp(id, episode.vid));
  }
  {
    CatItem c = title(0);
    strcpy(c.imdb, "tmdb:101");
    cat_definir_tudo(&c, 1, NULL, 0);
    char id[96];
    assert(cat_id_stream(0, 2, 5, id, sizeof id));
    assert(!strcmp(id, "tmdb:101:2:5"));
    // An anime/provider id retains its absolute-episode fallback convention.
    strcpy(c.imdb, "kitsu:101");
    cat_definir_tudo(&c, 1, NULL, 0);
    assert(cat_id_stream(0, 2, 5, id, sizeof id));
    assert(!strcmp(id, "kitsu:101:5"));
  }
  {
    CatItem c[2] = {title(0), title(0)};
    strcpy(c[0].imdb, "tmdb:101"); strcpy(c[1].imdb, "tmdb:101");
    c[0].tmdb = c[1].tmdb = 101;
    strcpy(c[0].tipo, "movie");
    CatEp e = ep(2, 5, 0); strcpy(e.vid, "tmdb:101:2:5");
    cat_definir_tudo(c, 2, NULL, 0);
    cat_definir_episodios(1, &e, 1);
    assert(cat_indice_titulo("tmdb:101", 0) == 0);
    assert(cat_indice_titulo("tmdb:101", 1) == 1);
    assert(cat_indice_por_tmdb_tipo(101, "movie") == 0);
    assert(cat_indice_por_tmdb_tipo(101, "series") == 1);
    assert(cat_indice_por_tmdb_tipo(101, "tv") == 1);
  }
  puts("PASS CW and Detail copies preserve published episode IDs");
  return 0;
}
