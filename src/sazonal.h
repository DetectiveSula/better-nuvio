// SEASONAL HOME ROW (owner, 26-27 Nov 2026: "Christmas favourites" just under
// Continue Watching in December, its title in a Christmassy face).
//
// A season is a date range, a TMDB keyword (looked up by name, so no id is
// hard-coded) and a row: key "season_<name>", title (Portuguese source string,
// translated by i18n like every row title). descoberta.c fetches the keyword's
// popular films and shows from TMDB and publishes them as a row while the season
// lasts; fileiras.c pins it under Continue Watching unless the person moved it.
// Settings › Appearance › Seasonal row turns it off (ajustes_sazonal).
//
// Pure: no network, no settings, no SDL. The date comes from the clock, or from
// NV_SAZONAL_DATA="MM-DD" in test and review builds.
#ifndef NV_SAZONAL_H
#define NV_SAZONAL_H

typedef struct {
  const char *chave;     // row key, "season_christmas"
  const char *titulo;    // row title (Portuguese source, i18n)
  const char *tag;       // TMDB keyword name, matched exactly (case-insensitive)
  int festiva;           // title face: 0 normal, 1 Christmas (TXT_ROW_FESTIVA), 2 Halloween (TXT_ROW_ASSUSTADORA)
  int mesIni, diaIni, mesFim, diaFim;   // inclusive; may wrap the new year (none does today)
} Sazonal;

// The season on that day, or NULL.
const Sazonal *sazonal_de(int mes, int dia);
// The season today (local time; NV_SAZONAL_DATA overrides in test builds).
const Sazonal *sazonal_atual(void);
// 1 when `chave` is a seasonal row key ("season_...").
int sazonal_eh_chave(const char *chave);
// The season of a row key, or NULL.
const Sazonal *sazonal_por_chave(const char *chave);

#endif
