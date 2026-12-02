#include "catalogo.h"
#include "mapa.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static CatItem items[2];
static int pediuIndice = -1, pediuAbrir, abrindo;
static long requestedTmdb;
static char requestedId[96];
int cat_n(void) { return 2; }
const CatItem *cat_item(int i) { return i >= 0 && i < 2 ? &items[i] : NULL; }
int desc_titulo_buscando(void) { return 0; }
void desc_pedir_titulo_tmdb(long id, const char *type) { (void)type; requestedTmdb = id; }
void desc_pedir_titulo(const char *id) { snprintf(requestedId, sizeof requestedId, "%s", id); }
#include "navigation.inc"

int main(int argc, char **argv) {
  assert(argc == 2);
  MapaObra a = {0}, b = {0};
  strcpy(a.imdb, "tt1000001"); strcpy(b.imdb, "tt10000010");
  strcpy(a.titulo, "Namesake"); strcpy(b.titulo, "Namesake");
  strcpy(a.tipo, "series"); strcpy(b.tipo, "series");
  a.tmdb = 101; b.tmdb = 102; a.ano = 2003; b.ano = 2013;
  a.catIndice = b.catIndice = 0;
  strcpy(items[0].imdb, b.imdb); strcpy(items[0].tipo, b.tipo);
  strcpy(items[0].titulo, b.titulo); items[0].tmdb = b.tmdb;
  strcpy(items[0].meta, "2013");
  if (!strcmp(argv[1], "cache")) {
    assert(vizChave(&a) != vizChave(&b));
    b.ano = a.ano;
    assert(!mapa_mesma_obra(&a, &b)); // equal years cannot override different IDs
    assert(vizChave(&a) != vizChave(&b));
    b = a; b.imdb[0] = 0;
    assert(mapa_mesma_obra(&a, &b)); // IMDb + verified TMDB bridge
    strcpy(b.tipo, "movie");
    assert(!mapa_mesma_obra(&a, &b) && vizChave(&a) != vizChave(&b));
    a.imdb[0] = b.imdb[0] = 0; a.tmdb = b.tmdb = 0;
    strcpy(b.tipo, a.tipo); b.ano = 2013;
    assert(!mapa_mesma_obra(&a, &b));
    assert(vizChave(&a) != vizChave(&b)); // provisional artwork includes the year
    strcpy(a.imdb, "provider:first"); strcpy(b.imdb, "provider:second");
    assert(!mapa_mesma_obra(&a, &b) && vizChave(&a) != vizChave(&b));
  } else if (!strcmp(argv[1], "navigation")) {
    abrirPagina(&a);
    assert(!pediuAbrir && pediuIndice == -1);
    assert(requestedTmdb == 101 && abrindo);
    // Once the catalogue contains the actual selected show, use that index.
    strcpy(items[1].imdb, a.imdb); strcpy(items[1].tipo, a.tipo);
    items[1].tmdb = a.tmdb;
    abrirPagina(&a);
    assert(pediuAbrir && pediuIndice == 1);
  } else assert(!"unknown mode");
  printf("PASS namesake %s\n", argv[1]);
}
