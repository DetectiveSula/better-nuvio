// Seasonal home row: season table and the festive face's coverage check
// (owner, 26-27 Nov 2026). See src/sazonal.h.
#include "../src/sazonal.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int txt_festiva_cobre(const char *s);
int main(void) {
  assert(!sazonal_de(11, 14) && !strcmp(sazonal_de(11, 15)->chave, "season_christmas"));   // from mid November
  assert(!strcmp(sazonal_de(12, 1)->chave, "season_christmas") && sazonal_de(12, 1)->festiva == 1);
  assert(sazonal_de(10, 20)->festiva == 2);   // Halloween: Nosifer
  assert(!strcmp(sazonal_de(12, 26)->chave, "season_christmas"));
  assert(!sazonal_de(12, 27) && !sazonal_de(1, 2));   // no New Year row (owner, 27 Nov 2026)
  assert(!sazonal_de(2, 14));   // no Valentine's row (owner, 27 Nov 2026)
  assert(!strcmp(sazonal_de(10, 1)->chave, "season_halloween") && !sazonal_de(9, 30) && !sazonal_de(11, 1));   // all of October
  assert(!sazonal_de(0, 5) && !sazonal_de(13, 1));
  setenv("NV_SAZONAL_DATA", "12-05", 1);
  assert(sazonal_atual() && !strcmp(sazonal_atual()->tag, "christmas"));
  setenv("NV_SAZONAL_DATA", "07-01", 1);
  assert(!sazonal_atual());
  assert(sazonal_eh_chave("season_christmas") && !sazonal_eh_chave("continue_watching") && !sazonal_eh_chave(NULL));
  assert(sazonal_por_chave("season_halloween") && !sazonal_por_chave("season_nope"));
  // The festive face: basic Latin and Latin-1 only.
  assert(txt_festiva_cobre("Christmas favourites") && txt_festiva_cobre("Favoris de No\xc3\xabl"));
  assert(!txt_festiva_cobre("\xc5\x9awi\xc4\x85teczne ulubione"));       // Polish
  assert(!txt_festiva_cobre("\xd0\xa0\xd0\xbe\xd0\xb6"));               // Cyrillic
  assert(!txt_festiva_cobre("") && !txt_festiva_cobre(NULL));
  puts("PASS: Christmas and Halloween by date only, keys, NV_SAZONAL_DATA, festive face only for Latin-1 titles");
  return 0;
}
