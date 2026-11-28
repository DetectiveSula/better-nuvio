// Seasonal home row: the season table and today's season. See sazonal.h.
#include "sazonal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static const Sazonal TEMPORADAS[] = {
  { "season_christmas", "Favoritos de Natal", "christmas", 1, 11, 15, 12, 26 },
  { "season_halloween", "Para o Halloween", "halloween", 2, 10, 1, 10, 31 },
};
#define N_TEMPORADAS ((int)(sizeof TEMPORADAS / sizeof TEMPORADAS[0]))

static int dentro(const Sazonal *s, int mes, int dia) {
  int d = mes * 100 + dia, ini = s->mesIni * 100 + s->diaIni, fim = s->mesFim * 100 + s->diaFim;
  return ini <= fim ? d >= ini && d <= fim : d >= ini || d <= fim;   // wraps the new year
}

const Sazonal *sazonal_de(int mes, int dia) {
  if (mes < 1 || mes > 12 || dia < 1 || dia > 31) return NULL;
  for (int i = 0; i < N_TEMPORADAS; i++)
    if (dentro(&TEMPORADAS[i], mes, dia)) return &TEMPORADAS[i];
  return NULL;
}

const Sazonal *sazonal_atual(void) {
  int mes, dia;
#ifdef NV_SAZONAL_DATA_FIXA
  // Review builds only (Android has no environment): -DNV_SAZONAL_DATA_FIXA=1205.
  return sazonal_de(NV_SAZONAL_DATA_FIXA / 100, NV_SAZONAL_DATA_FIXA % 100);
#endif
  const char *e = getenv("NV_SAZONAL_DATA");
  if (e && sscanf(e, "%d-%d", &mes, &dia) == 2) return sazonal_de(mes, dia);
  time_t t = time(NULL);
  struct tm tmv;
  if (!localtime_r(&t, &tmv)) return NULL;
  return sazonal_de(tmv.tm_mon + 1, tmv.tm_mday);
}

int sazonal_eh_chave(const char *chave) {
  return chave && !strncmp(chave, "season_", 7);
}

const Sazonal *sazonal_por_chave(const char *chave) {
  if (!sazonal_eh_chave(chave)) return NULL;
  for (int i = 0; i < N_TEMPORADAS; i++)
    if (!strcmp(TEMPORADAS[i].chave, chave)) return &TEMPORADAS[i];
  return NULL;
}
