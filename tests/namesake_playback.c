#define NV_CW_IDENTITY_MAIN existing_identity_tests
#include "cw_addon_identity.c"
#include "proximo.h"

int main(void) {
  assert(existing_identity_tests() == 0);
  const char *ids[] = {"tt1000001", "tt10000010"};
  CatItem copies[4] = {title(0), title(0), title(0), title(0)};
  CatEp episodes[2][2] = {{0}};
  for (int show = 0; show < 2; show++) {
    snprintf(copies[show].imdb, sizeof copies[show].imdb, "%s:2:3", ids[show]);
    strcpy(copies[show + 2].imdb, ids[show]);
    strcpy(copies[show].titulo, "Namesake");
    strcpy(copies[show + 2].titulo, "Namesake");
    for (int e = 0; e < 2; e++) {
      episodes[show][e].temporada = 2; episodes[show][e].episodio = 3 + e;
      snprintf(episodes[show][e].vid, sizeof episodes[show][e].vid, "%s:2:%d", ids[show], 3 + e);
      snprintf(episodes[show][e].nome, sizeof episodes[show][e].nome, "Show %d episode %d", show, e);
    }
  }
  cat_definir_tudo(copies, 4, NULL, 0);
  for (int show = 0; show < 2; show++) cat_definir_episodios(show + 2, episodes[show], 2);
  for (int show = 0; show < 2; show++) {
    int ix = cat_indice_titulo(copies[show].imdb, show);
    assert(ix == show + 2);
    CatEp loaded[2] = {*cat_episodio(ix, 0), *cat_episodio(ix, 1)};
    int next = prox_indice_seguinte(loaded, 2, 2, 3);
    assert(next == 1);
    char request[96];
    assert(cat_id_stream(ix, loaded[next].temporada, loaded[next].episodio, request, sizeof request));
    assert(!strcmp(request, episodes[show][1].vid));
    assert(cat_id_stream(show, 2, 3, request, sizeof request));
    assert(!strcmp(request, episodes[show][0].vid));
  }
  puts("PASS namesake Continue Watching and Next request their own show's episodes");
}
