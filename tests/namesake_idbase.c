#include "idbase.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
  const char *ids[] = {"provider:show:first", "provider:show:second"};
  char base[96]; int t, e;
  for (unsigned i = 0; i < 2; i++) {
    idbase_copiar(ids[i], base, sizeof base);
    assert(!strcmp(base, ids[i]));
  }
  idbase_copiar("provider:show:first:2:3", base, sizeof base);
  assert(!strcmp(base, ids[0]));
  idbase_episodio("provider:show:first:2:3", &t, &e);
  assert(t == 2 && e == 3);
  idbase_copiar("kitsu:123:17", base, sizeof base);
  assert(!strcmp(base, "kitsu:123"));
  idbase_episodio("kitsu:123:17", &t, &e); assert(t == -1 && e == 17);
  idbase_copiar("tmdb:101:2:3", base, sizeof base);
  assert(!strcmp(base, "tmdb:101"));
  idbase_copiar("tt1000001:2:3", base, sizeof base);
  assert(!strcmp(base, "tt1000001"));
  puts("PASS opaque provider bases and conventional episode suffixes");
}
